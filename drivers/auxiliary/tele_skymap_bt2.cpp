/*******************************************************************************
  Copyright(c) 2017 Jasem Mutlaq. All rights reserved.

  INDI SkySafar Middleware Driver.

  The driver expects a heartbeat from the client every X minutes. If no heartbeat
  is received, the driver executes the shutdown procedures.

  This program is free software; you can redistribute it and/or modify it
  under the terms of the GNU General Public License as published by the Free
  Software Foundation; either version 2 of the License, or (at your option)
  any later version.

  This program is distributed in the hope that it will be useful, but WITHOUT
  ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
  FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
  more details.

  You should have received a copy of the GNU Library General Public License
  along with this library; see the file COPYING.LIB.  If not, write to
  the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
  Boston, MA 02110-1301, USA.

  The full GNU General Public License is included in this distribution in the
  file called LICENSE.
*******************************************************************************/
#include "tele_skymap_bt2.h"

#include <frameobject.h>
#include <unistd.h>
#include "baseclient.h"

#include <stdio.h>
#include <string.h>



#include "indicom.h"

#include <cerrno>
#include <cstring>

#include <fcntl.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#ifdef __FreeBSD__
#include <netinet/in.h>
#endif

#if PY_MAJOR_VERSION >= 3
#   define INIT_MODULE PyInit_tele_skymap_bt2_pycpp_module
    extern "C" PyObject* INIT_MODULE();
#else
#   define INIT_MODULE inittele_skymap_bt2_pycpp_module
    extern "C" void INIT_MODULE();
#endif

// We declare unique pointer to my lovely German Shephard Tommy (http://indilib.org/images/juli_tommy.jpg)
// Rest in Peace Tommy 2013-2018
static std::unique_ptr<TeleSkymapBT2> tommyGoodBoy(new TeleSkymapBT2());

void ISGetProperties(const char *dev)
{
    tommyGoodBoy->ISGetProperties(dev);
}

void ISNewSwitch(const char *dev, const char *name, ISState *states, char *names[], int n)
{
    tommyGoodBoy->ISNewSwitch(dev, name, states, names, n);
}

void ISNewText(const char *dev, const char *name, char *texts[], char *names[], int n)
{
    tommyGoodBoy->ISNewText(dev, name, texts, names, n);
}

void ISNewNumber(const char *dev, const char *name, double values[], char *names[], int n)
{
    tommyGoodBoy->ISNewNumber(dev, name, values, names, n);
}

void ISNewBLOB(const char *dev, const char *name, int sizes[], int blobsizes[], char *blobs[], char *formats[],
               char *names[], int n)
{
    INDI_UNUSED(dev);
    INDI_UNUSED(name);
    INDI_UNUSED(sizes);
    INDI_UNUSED(blobsizes);
    INDI_UNUSED(blobs);
    INDI_UNUSED(formats);
    INDI_UNUSED(names);
    INDI_UNUSED(n);
}
void ISSnoopDevice(XMLEle *root)
{
    tommyGoodBoy->ISSnoopDevice(root);
}

int getExePath(char dirNameBuffer[], int bufSize)
{
    // Read the symbolic link '/proc/self/exe'.
    const char *linkName = "/proc/self/exe";
    const int ret = int(readlink(linkName, dirNameBuffer, bufSize - 1));
    if(ret >= 0){
        for(int i = ret -1;i >= 0;i--){
            if(dirNameBuffer[i] == '/'){
                dirNameBuffer[i] = '\0';
                break;
            }
            dirNameBuffer[i] = '\0';
        }
    }
    return ret;
}


TeleSkymapBT2::TeleSkymapBT2()
{
    m_pMainNamespace = nullptr;
    m_pMainModule = nullptr;
    m_pPyCppModule = nullptr;
    setVersion(0, 1);
    setDriverInterface(AUX_INTERFACE);
    mIsClientThreadRunning = false;

    DBG_SCOPE = INDI::Logger::getInstance().addDebugLevel("Scope Verbose", "SCOPE");
    PyImport_AppendInittab((char*)"tele_skymap_bt2_pycpp_module", INIT_MODULE);
    Py_Initialize();
#if PY_VERSION_HEX < 0x03090000
    if (!PyEval_ThreadsInitialized()) {
    	PyEval_InitThreads(); 
    }
#endif

    //https://stackoverrun.com/ja/q/2425936

    const size_t bufSize = PATH_MAX + 1;
    char pyPath[bufSize];
    char dirPath[bufSize];
    if(getExePath(dirPath, bufSize) < 0){
        LOG_INFO("Can not get exe path.");
        return;
    }
    PyObject* sysPath = PySys_GetObject("path"); 
    PyObject *path = PyUnicode_FromString(dirPath);
    if(path != NULL){
        PyList_Insert(sysPath, 0, path);
        Py_DECREF(path);
    }
    m_pMainThreadState = PyEval_SaveThread();
}

TeleSkymapBT2::~TeleSkymapBT2()
{
    LOG_INFO("TeleSkymap Destractor");
    // =================================================================
    // ★【最重要】まず最初にメインスレッドのPythonコンテキスト（GIL）を復元する
    // =================================================================
    if (m_pMainThreadState != nullptr) {
        PyEval_RestoreThread(m_pMainThreadState);
        m_pMainThreadState = nullptr; // 二重復元防止
    }

    stopClientThread();
    if(m_pPyCppModule != NULL) delete m_pPyCppModule;
    if(m_pMainNamespace != nullptr) delete m_pMainNamespace;
    if(m_pMainModule != nullptr) delete m_pMainModule;
    
    Py_Finalize();
}

const char *TeleSkymapBT2::getDefaultName()
{
    return "TeleSkymapBT2";
}

bool TeleSkymapBT2::Connect()
{
    return startClient();
}

bool TeleSkymapBT2::Disconnect()
{
    stopClient();
    return true;
}

bool TeleSkymapBT2::initProperties()
{
    INDI::DefaultDevice::initProperties();
    addDebugControl();

    IUFillSwitch(&ServerControlS[SERVER_ENABLE], "SERVER_ENABLE", "Enabled", ISS_ON);
    IUFillSwitch(&ServerControlS[SERVER_DISABLE], "SERVER_DISABLE", "Disabled", ISS_OFF);
    IUFillSwitchVector(&ServerControlSP, ServerControlS, 2, getDeviceName(), "TeleSkymapBT2_SERVER", "Server", MAIN_CONTROL_TAB, IP_RW,
                       ISR_1OFMANY, 0, IPS_IDLE);

    IUFillText(&ActiveDeviceT[ACTIVE_TELESCOPE], "TELE_SKYMAP_ACTIVE_TELESCOPE", "Telescope", "Telescope Simulator");
    IUFillTextVector(&ActiveDeviceTP, ActiveDeviceT, 1, getDeviceName(), "TELE_SKYMAP_ACTIVE_DEVICES", "Active devices",
                     OPTIONS_TAB, IP_RW, 60, IPS_IDLE);


    // char buf[128];
    // if(IUGetConfigText(getDeviceName(), "TELE_SKYMAP_ACTIVE_DEVICES", "Active devices", buf, 128) == 0){        
    //     LOG_INFO(buf);        
    // }

    setDefaultPollingPeriod(100);

    return true;
}

void TeleSkymapBT2::ISGetProperties(const char *dev)
{
    //  First we let our parent populate
    DefaultDevice::ISGetProperties(dev);
    defineText(&ActiveDeviceTP);
    loadConfig(true);
}

bool TeleSkymapBT2::ISNewText(const char *dev, const char *name, char *texts[], char *names[], int n)
{
    if (dev != nullptr && strcmp(dev, getDeviceName()) == 0)
    {
        if (!strcmp(ActiveDeviceTP.name, name)){
            if(strcmp(ActiveDeviceTP.tp[0].text, texts[0]) == 0) return true;
            IUUpdateText(&ActiveDeviceTP, texts, names, n);

            DEBUGF(DBG_SCOPE, "TeleSkymapBT2::ISNewText ActiveDevice = %s", texts[0]);

            LOG_INFO("New Active Device");
            LOG_INFO(texts[0]);
            ActiveDeviceTP.s = IPS_OK;
            IDSetText(&ActiveDeviceTP, nullptr);
            bool isRunning = mIsClientThreadRunning;
            stopClient();
            if(isRunning) startClient();
            return true;       
        }
    }

    return INDI::DefaultDevice::ISNewText(dev, name, texts, names, n);
}

bool TeleSkymapBT2::ISNewSwitch(const char *dev, const char *name, ISState *states, char *names[], int n)
{
    if (dev != nullptr && strcmp(dev, getDeviceName()) == 0)
    {
        if (!strcmp(ServerControlSP.name, name))
        {
            bool rc = false;

            if (!strcmp(IUFindOnSwitchName(states, names, n), ServerControlS[SERVER_ENABLE].name))
            {
                // If already working, do nothing
                if (ServerControlS[SERVER_ENABLE].s == ISS_ON)
                {
                    ServerControlSP.s = IPS_OK;
                    IDSetSwitch(&ServerControlSP, nullptr);
                    return true;
                }

                rc                = startClient();
                ServerControlSP.s = (rc ? IPS_OK : IPS_ALERT);
            }
            else
            {
                if (!strcmp(IUFindOnSwitchName(states, names, n), ServerControlS[SERVER_DISABLE].name))
                {
                    // If already working, do nothing
                    if (ServerControlS[SERVER_DISABLE].s == ISS_ON)
                    {
                        ServerControlSP.s = IPS_IDLE;
                        IDSetSwitch(&ServerControlSP, nullptr);
                        return true;
                    }

                    rc                = stopClient();
                    ServerControlSP.s = (rc ? IPS_IDLE : IPS_ALERT);
                }
            }

            IUUpdateSwitch(&ServerControlSP, states, names, n);
            IDSetSwitch(&ServerControlSP, nullptr);
            return true;
        }
    }

    return DefaultDevice::ISNewSwitch(dev, name, states, names, n);
}

bool TeleSkymapBT2::saveConfigItems(FILE *fp)
{
    IUSaveConfigText(fp, &ActiveDeviceTP);
   return true;
}


bool TeleSkymapBT2::updateProperties()
{
    INDI::DefaultDevice::updateProperties();
 
    // if (isConnected())
    // {
    //     defineSwitch(&ServerControlSP);
    // }
    // else
    // {
    //     deleteProperty(ServerControlSP.name);
    // }

    return true;
}

void TeleSkymapBT2::TimerHit()
{
    if (!isConnected())
        return;


    SetTimer(POLLMS);
}

void *TeleSkymapBT2::startClientThread(void *args)
{
    TeleSkymapBT2 *me = (TeleSkymapBT2*)args;
    me->mIsClientThreadRunning = true;

    PyGILState_STATE gstate = PyGILState_Ensure(); // Acquire GIL.
    me->startClientThreadMain();
    PyGILState_Release(gstate); // Release GIL.

    me->mIsClientThreadRunning = false;
    return NULL;
}

std::string handle_pyerror()
{
    using namespace boost::python;
    using namespace boost;

    PyObject *exc,*val,*tb;
    object formatted_list, formatted;
    PyErr_Fetch(&exc,&val,&tb);
    handle<> hexc(exc),hval(allow_null(val)),htb(allow_null(tb)); 
    object traceback(import("traceback"));
    if (!tb) {
        object format_exception_only(traceback.attr("format_exception_only"));
        formatted_list = format_exception_only(hexc,hval);
    } else {
        object format_exception(traceback.attr("format_exception"));
        formatted_list = format_exception(hexc,hval,htb);
    }
    formatted = str("\n").join(formatted_list);
    return extract<std::string>(formatted);
}
 
 
void TeleSkymapBT2::onInitRequired(void *arg)
{
    TeleSkymapBT2 *me = (TeleSkymapBT2 *)arg;
    me->onInitRequiredMain();
}
void TeleSkymapBT2::onInitRequiredMain()
{
    LOG_INFO("onInitRequiredMain");
}

void TeleSkymapBT2::startClientThreadMain()
{
    if(m_pPyCppModule == NULL){
        m_pPyCppModule = new TeleSkymapBT2PyCppModule();
        m_pPyCppModule->setArg(this);
        m_pPyCppModule->setDevName(getDefaultName());
        m_pPyCppModule->setInitRequestCallback(onInitRequired);
    }
    m_pPyCppModule->setRunningStatus(true);

    (*m_pMainNamespace)["teleSkymapObject"]= *m_pPyCppModule;

    std::string devName = ActiveDeviceT[ACTIVE_TELESCOPE].text;
    LOG_INFO(devName.c_str());
    (*m_pMainNamespace)["activeDevice"]= devName;

    const size_t bufSize = PATH_MAX + 1;
    char pyPath[bufSize];
    char dirPath[bufSize];
    if(getExePath(dirPath, bufSize) < 0){
        LOG_INFO("Can not get exe path.");
        return;
    }
    sprintf(pyPath, "%s/tele_skymap_bt2_client.py", dirPath);
    LOG_INFO(pyPath);

    try{
        LOG_INFO("Start client");
        exec_file(pyPath, *m_pMainNamespace, *m_pMainNamespace);
        LOG_INFO("End client");
    }
    catch(boost::python::error_already_set &ee){
        // if (PyErr_Occurred()) {
        //     std::string msg = handle_pyerror(); 
        //     LOG_INFO(msg.c_str());
        //     FILE *fp = fopen("A.txt", "at");
        //     fprintf(fp, "%s\n", msg.c_str());
        //     fclose(fp);
        // }
        // boost::python::handle_exception();
        // PyErr_Clear();
        // return;

        FILE *fp;
        LOG_INFO("error_already_set");
        PyObject *ptype, *pvalue, *ptraceback;
        PyErr_Fetch(&ptype, &pvalue, &ptraceback);
        PyErr_NormalizeException(&ptype, &pvalue, &ptraceback);
         //Extract error message
        handle<> hType(ptype);
        object extype(hType);
        handle<> hTraceback(ptraceback);
        object traceback(hTraceback);
        //Extract line number (top entry of call stack)
        // if you want to extract another levels of call stack
        // also process traceback.attr("tb_next") recurently
        object t = traceback;
        while(t != NULL){
            long lineno = extract<long> (t.attr("tb_lineno"));
            std::string filename = extract<std::string>(t.attr("tb_frame").attr("f_code").attr("co_filename"));
            std::string funcname = extract<std::string>(t.attr("tb_frame").attr("f_code").attr("co_name"));

            char tmp[1024];
            sprintf(tmp, "Python error line: %d   file: %s  func: %s", lineno, filename.c_str(), funcname.c_str());
            LOG_INFO(tmp);
            fp = fopen("A.txt", "at");
            fprintf(fp, "%s\n", tmp);
            fclose(fp);
            t = t.attr("tb_next");
        }
        return;
    }
    catch(std::exception e){
        LOG_INFO(e.what());
        LOG_INFO("Start client failed");
        return;
    }
    LOG_INFO("Client Closed");
}

void TeleSkymapBT2::stopClientThread()
{
    if(!mIsClientThreadRunning){
        LOG_INFO("Client already stopped");
        return;
    } 
    m_pPyCppModule->setRunningStatus(false);



// 1. まずPythonのメインループのフラグを落とす
    m_pPyCppModule->setRunningStatus(false);
// 2. 【最重要】C++側から直接、INDIサーバーとのソケット通信を物理的に切断する
    // これにより、CatsMount等からの定期メッセージはソケットレベルで完全に遮断され、
    // 裏で動いている通信スレッド（processSocket）は「ソケットが閉じられた」ことを検知して
    // 自発的かつ即座に安全に受信ループを終了します。
    PyGILState_STATE gstate = PyGILState_Ensure();
    try {
        // Pythonの `indiclient`（実体はC++のINDI::BaseClientを継承したもの）を取得
        object main_module = import("__main__");
        if ((*m_pMainNamespace).has_key("indiclient")) {
            // Python上の indiclient オブジェクトの参照を取得
            object py_client = main_module.attr("indiclient");
            
            // boost::python の extract を使って、C++の INDI::BaseClient ポインタとして取り出す
            extract<INDI::BaseClient*> get_client(py_client);
            if (get_client.check()) {
                INDI::BaseClient* client = get_client();
                if (client && client->isServerConnected()) {
                    LOG_INFO("Closing INDI socket from C++ side directly...");
                    client->disconnectServer(); // C++の関数を直接叩いてソケットを閉じる
                }
            }
        }
    } catch (error_already_set const &) {
        PyErr_Print();
    }
    PyGILState_Release(gstate);

/*
    // 2. GILを確実に確保した状態で、Python側のINDIクライアントを完全破棄する
    PyGILState_STATE gstate = PyGILState_Ensure();
    try {
        // Pythonの `shutdown_client()` 関数を実行する
        object main_module = import("__main__");
        if ((*m_pMainNamespace).has_key("shutdownClient")) {
            object shutdown_func = main_module.attr("shutdownClient");
            shutdown_func(); // Python側で明示的に切断＆delを実行
        }
    } catch (error_already_set const &) {
        PyErr_Print();
    }
    PyGILState_Release(gstate); // GIL解放

    pthread_join(mClientThread, NULL);

    gstate = PyGILState_Ensure();
    PyGILState_Release(gstate); // GIL解放
*/
    LOG_INFO("Client stopped");    
}

bool TeleSkymapBT2::startClient()
{
    if(mIsClientThreadRunning){
        LOG_INFO("Client already started");
        return true;
    } 

    LOG_INFO("Start Client..............");
    PyGILState_STATE gstate;
    gstate = PyGILState_Ensure(); // Acquire GIL.
    // Use scope to force destruction while GIL is held.
    {
        if(m_pMainModule == nullptr) m_pMainModule = new object();
        if(m_pMainNamespace == nullptr) m_pMainNamespace = new dict();
        (*m_pMainModule) = import("__main__");
        (*m_pMainNamespace) = extract<dict>(m_pMainModule->attr("__dict__"));

        object pycpp_module = import("tele_skymap_bt2_pycpp_module");
    }
    PyGILState_Release(gstate); // Release GIL.
    pthread_create(&mClientThread, NULL, startClientThread, this);

    LOG_INFO("Client started");
    return true;
}

bool TeleSkymapBT2::stopClient()
{
    LOG_INFO("Stop Client..............");
    stopClientThread();
    LOG_INFO("Client Stopped");
    return true;
}


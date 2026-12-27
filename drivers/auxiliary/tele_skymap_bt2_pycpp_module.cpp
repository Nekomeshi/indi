#include <boost/python.hpp>

#include "tele_skymap_bt2_pycpp_module.hpp"
#include <semaphore.h>
#include <pthread.h>
#include "indicom.h"
#include "indilogger.h"
#undef DEBUG
#undef DEBUGF

#define LOG_ERROR_DEVICE(device, txt)  DEBUGDEVICE((device), INDI::Logger::DBG_ERROR, (txt))
#define LOG_WARN_DEVICE(device, txt)   DEBUGDEVICE((device),INDI::Logger::DBG_WARNING, (txt))
#define LOG_INFO_DEVICE(device, txt)   DEBUGDEVICE((device),INDI::Logger::DBG_SESSION, (txt))
#define LOG_DEBUG_DEVICE(device, txt)  DEBUGDEVICE((device),INDI::Logger::DBG_DEBUG, (txt))
#define LOG_EXTRA1_DEVICE(device, txt)  DEBUGDEVICE((device),INDI::Logger::DBG_EXTRA_1, (txt))
#define LOG_EXTRA2_DEVICE(device, txt)  DEBUGDEVICE((device),INDI::Logger::DBG_EXTRA_2, (txt))
#define LOG_EXTRA3_DEVICE(device, txt)  DEBUGDEVICE((device),INDI::Logger::DBG_EXTRA_3, (txt))

#define LOGF_ERROR_DEVICE(device, fmt, ...) DEBUGFDEVICE((device),INDI::Logger::DBG_ERROR, (fmt), __VA_ARGS__)
#define LOGF_WARN_DEVICE(device, fmt, ...)  DEBUGFDEVICE((device),INDI::Logger::DBG_WARNING, (fmt), __VA_ARGS__)
#define LOGF_INFO_DEVICE(device, fmt, ...)  DEBUGFDEVICE((device),INDI::Logger::DBG_SESSION, (fmt), __VA_ARGS__)
#define LOGF_DEBUG_DEVICE(device, fmt, ...) DEBUGFDEVICE((device),INDI::Logger::DBG_DEBUG, (fmt), __VA_ARGS__)
#define LOGF_EXTRA1_DEVICE(device, fmt, ...) DEBUGFDEVICE((device),INDI::Logger::DBG_EXTRA_1, (fmt), __VA_ARGS__)
#define LOGF_EXTRA2_DEVICE(device, fmt, ...) DEBUGFDEVICE((device),INDI::Logger::DBG_EXTRA_2, (fmt), __VA_ARGS__)
#define LOGF_EXTRA3_DEVICE(device, fmt, ...) DEBUGFDEVICE((device),INDI::Logger::DBG_EXTRA_3, (fmt), __VA_ARGS__)

using namespace boost::python;

BOOST_PYTHON_MODULE(tele_skymap_bt2_pycpp_module)
{
    class_<TeleSkymapBT2PyCppModule>("TeleSkymapBT2PyCppModule")
        .def("getRunningStatus", &TeleSkymapBT2PyCppModule::getRunningStatus)
        .def("showPyMessage", &TeleSkymapBT2PyCppModule::showPyMessage)
        .def("initRequest", &TeleSkymapBT2PyCppModule::initRequest);
}


pthread_mutex_t   gLockRunningStatus;
bool gRunningStatus;
void *TeleSkymapBT2PyCppModule::sCBArg = NULL;
std::string TeleSkymapBT2PyCppModule::sDevName = "";

TeleSkymapBT2PyCppModule::TeleSkymapBT2PyCppModule()
{
    onInitRequest = NULL;
    pthread_mutex_init(&gLockRunningStatus, NULL);
    gRunningStatus = false;
}
TeleSkymapBT2PyCppModule::~TeleSkymapBT2PyCppModule()
{

}
void TeleSkymapBT2PyCppModule::setArg(void *arg)
{
    sCBArg = arg;
}

void debugWrite(const char *msg)
{
    FILE *fp = fopen("AAAA.txt", "at");
    if(fp != nullptr){
        fprintf(fp, msg);
        fclose(fp);
    }
}

void TeleSkymapBT2PyCppModule::setDevName(std::string devName)
{
    sDevName = devName;
}

void TeleSkymapBT2PyCppModule::showPyMessage(std::string msg)
{
    LOG_INFO_DEVICE(sDevName.c_str(), msg.c_str());
}

bool TeleSkymapBT2PyCppModule::getRunningStatus()
{
    bool res;
    debugWrite("1");
//    pthread_mutex_lock(&gLockRunningStatus);
    debugWrite("2");
    res = gRunningStatus;
        debugWrite("3");

//    pthread_mutex_unlock(&gLockRunningStatus);
        debugWrite("4");

    return res;
}
void TeleSkymapBT2PyCppModule::setRunningStatus(bool sts)
{
    debugWrite("5");
//    pthread_mutex_lock(&gLockRunningStatus);
    debugWrite("6");
    gRunningStatus = sts;
    debugWrite("7");
//    pthread_mutex_unlock(&gLockRunningStatus);
    debugWrite("8");
}
void TeleSkymapBT2PyCppModule::initRequest()
{
    if(onInitRequest != NULL) onInitRequest(sCBArg);
}

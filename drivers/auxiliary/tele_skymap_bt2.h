#ifndef __TELE_SKYMAP_BT2_H__
#define __TELE_SKYMAP_BT2_H__

#include <boost/python.hpp>

using namespace boost::python;

#include "tele_skymap_bt2_pycpp_module.hpp"
#include "defaultdevice.h"
#include <memory>

class TeleSkymapBT2 : public INDI::DefaultDevice
{
    public:
        TeleSkymapBT2();
        virtual ~TeleSkymapBT2();

        virtual void ISGetProperties(const char *dev);
        virtual bool ISNewText(const char *dev, const char *name, char *texts[], char *names[], int n);
        virtual bool ISNewSwitch(const char *dev, const char *name, ISState *states, char *names[], int n);

        static void *startClientThread(void *args);

    protected:
        virtual bool initProperties();

        virtual void TimerHit();

        virtual bool Connect();
        virtual bool Disconnect();
        virtual const char *getDefaultName();

        virtual bool saveConfigItems(FILE *fp);
        virtual bool updateProperties();


    private:
        TeleSkymapBT2PyCppModule    *m_pPyCppModule;
        object *m_pMainModule;
        dict *m_pMainNamespace;
	PyThreadState *m_pMainThreadState;
	
	uint32_t DBG_SCOPE;
        void startClientThreadMain();
        void stopClientThread();
        pthread_t mClientThread;
        bool mIsClientThreadRunning;
        bool startClient();
        bool stopClient();

        static void onInitRequired(void *arg);
        void onInitRequiredMain();

        // Active Devices
        ITextVectorProperty ActiveDeviceTP;
        IText ActiveDeviceT[1] {};
        enum
        {
            ACTIVE_TELESCOPE
        };

        // Server Control
        ISwitchVectorProperty ServerControlSP;
        ISwitch ServerControlS[2];
        enum
        {
            SERVER_ENABLE,
            SERVER_DISABLE
        };

};

#endif

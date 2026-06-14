#ifndef __TELE_SKYMAP_BT2_PYCPP_MODULE_HPP__
#define __TELE_SKYMAP_BT2_PYCPP_MODULE_HPP__

class TeleSkymapBT2PyCppModule{
public:
    TeleSkymapBT2PyCppModule();
    virtual ~TeleSkymapBT2PyCppModule();
    void setArg(void *arg);
    void setDevName(std::string devName);
    bool getRunningStatus();
    void setRunningStatus(bool sts);
    void initRequest();
    void setInitRequestCallback(void (*f)(void *)){
        onInitRequest = f;
    }
    void showPyMessage(std::string msg);
private:
    static void *sCBArg;

    static std::string sDevName;
    void (*onInitRequest)(void *);
};

#endif
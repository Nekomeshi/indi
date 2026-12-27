#include "catsMountCtrl.h"
#include "indicom.h"
#include <mutex>
#include <string.h>

#include <chrono>
#include <thread>
#include <termios.h>


#define CMD_GET_VER         'V'
#define CMD_RESET           'R'
#define CMD_INIT_POS        'I'
#define CMD_GET_POS         'P'
#define CMD_GET_STATUS      'T'
#define CMD_MOVE            'M'
#define CMD_MAXSPEED_MOVE   'X'
#define CMD_RUN_GOTO        'G'
#define CMD_ABORT_GOTO      'A'

#define RES_OK              'o'
#define RES_UNKNOWN_CMD     'u'
#define RES_CMD_FMT_ERROR   'f'
#define RES_NOT_INIT        'i'
#define RES_INVALID_MOTOR   'm'
#define RES_INVALID_VALUE   'v'
#define RES_INVALID_STATUS  't'


#define AXIS_RA_CHAR    '0'
#define AXIS_DEC_CHAR   '1'


#define STOP_CHAR       '\n'


#define SERIAL_TIMEOUT 1 //seconds
//#define NJP_DEBUG(priority, devName, msg) INDI::Logger::getInstance().print(devName,  priority, __FILE__, __LINE__, msg)
//#define NJP_DEBUGF(priority, devName, msg, ...)  INDI::Logger::getInstance().print(devName, priority, __FILE__, __LINE__, msg, __VA_ARGS__)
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

#define COM_BUF_SIZE 32
#define MIN(a, b) ((a) < (b)? (a):(b))

#define ROT_HOUR_PER_SEC (24.0/86164.091)//(23*3600 + 56*60 + 4.09))

const double CatsMountCtrl::SLEW_RATES[] = {1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0, 1000000.0};
const char * const CatsMountCtrl::SLEW_RATE_NAME[] = {"Guide", "2x", "4x", "8x", "16x", "32x", "64x", "MAX"};
const int CatsMountCtrl::SLEW_RATE_NAME_NUM = 8;


CatsMountCtrl::CatsMountCtrl(std::string devName, int dbgScope)
{
    DBG_SCOPE = dbgScope;
    mInitRa = 0;
    mInitDec = 0;
    mInitEncRa = 0;
    mInitEncDec = 0;
    mCurrentEncRa = 0;
    mCurrentEncDec = 0;

    mInitTime = 0.0;
    mPortFD = -1;
    mLatitude = -720;
    mLongitude = -720;
    mJulianDay = -1;
    mUtcOffset = -13;
    mHourPerStepRa = 0.0;
    mDegreePerStepDec = 0.0;
    mDevName = devName;
    mStepRa = 8000;
    mStepDec = 8000;
    mIsStepRaInv = false;
    mIsStepDecInv = false;

    mFoVWidth = -1.0;
    mFoVHeight = -1.0;
    mFoVRotFromNorth = 0.0;
    mIsSlewing = false;

}

CatsMountCtrl::~CatsMountCtrl()
{
}

void CatsMountCtrl::Debug([[maybe_unused]] int priority, const char *msg)
{
    LOG_INFO_DEVICE(mDevName.c_str(),msg);
//    DEBUGDEVICE( mDevName.c_str(),priority,msg);
}
void CatsMountCtrl::Debugf([[maybe_unused]]int priority, const char *msg, ...)
{
    va_list ap;
    va_start( ap, msg );
    LOGF_INFO_DEVICE(mDevName.c_str(),msg, ap);
//    DEBUGFDEVICE( mDevName.c_str(),priority,msg, ap);
}

void CatsMountCtrl::setEncoderStep(int stepRa, bool isRaInv, int stepDec, bool isDecInv)
{
    //because by changing step, current ra/dec move to wrong position. So set current ra/dec as a initial position first.
    double ra, dec;
    if(getRaDec(&ra, &dec)){
        setRaDec(ra, dec);
    }

    mStepRa = stepRa;
    mStepDec = stepDec;
    mIsStepRaInv = isRaInv;
    mIsStepDecInv = isDecInv;

    mHourPerStepRa = 24.0/(double)stepRa * (isRaInv ? -1.0:1.0);
    mDegreePerStepDec = 360.0/(double)stepDec * (isDecInv ? -1.0:1.0);
}
std::mutex mtx;

bool CatsMountCtrl::sendAndResvCommand(const uint8_t cmd[], int sendBytes, uint8_t *resvData, int *resvBytes){
    std::lock_guard<std::mutex> lock(mtx);

    if(!isConditionSet()){
        Debug(DBG_SCOPE, "CatsMountCtrl::sendAndResvCommand Port Not Open");
        return false;
    }
    tcflush(mPortFD,TCIOFLUSH);//clear buffer before start communicating otherwise tty_read gets gabage.
    int nBytesWritten;

    int res = tty_write(mPortFD, (const char *)cmd, sendBytes, &nBytesWritten);
    if(res != TTY_OK){
        Debugf(DBG_SCOPE, "CatsMountCtrl::sendAndResvCommand Send Error code = 0x%04x", res);
        char errstr[MAXRBUF] = {0};
        tty_error_msg(res, errstr, MAXRBUF);
        Debugf(DBG_SCOPE, errstr);
        return false;
    }
    
    if(sendBytes != nBytesWritten){
        Debug(DBG_SCOPE, "CatsMountCtrl::sendAndResvCommand Error Can not write all data");
        char errstr[MAXRBUF] = {0};
        tty_error_msg(res, errstr, MAXRBUF);
        Debugf(DBG_SCOPE, errstr);
        return false;
    }
    if(resvData == nullptr || resvBytes == nullptr) return true;

    res = tty_read_section(mPortFD, (char *)resvData, STOP_CHAR, SERIAL_TIMEOUT, resvBytes);
    if(res != TTY_OK){
        Debugf(DBG_SCOPE, "CatsMountCtrl::sendAndResvCommand Resv Error code = 0x%04x", res);
        char errstr[MAXRBUF] = {0};
        tty_error_msg(res, errstr, MAXRBUF);
        Debugf(DBG_SCOPE, errstr);
        return false;
    }
    resvData[*resvBytes - 1] = '\0';    //replace '\n' to '\0'
    return true;
}


// #define CMD_RESET       'R'
// #define CMD_SET_SPEED   'S'


void CatsMountCtrl::showComResponse(uint8_t *res, int resvSize)
{
    switch(res[0]){
        case RES_OK:
            Debugf(DBG_SCOPE, "CatsMountCtrl::showComError NoError ResvSize = %d", resvSize);
            break;
        case RES_UNKNOWN_CMD:
            Debugf(DBG_SCOPE, "CatsMountCtrl::showComError Unknown Command %s ResvSize = %d", res, resvSize);
            break;
        case RES_CMD_FMT_ERROR:
            Debugf(DBG_SCOPE, "CatsMountCtrl::showComError Format Error %s ResvSize = %d", res, resvSize);
            break;
        case RES_NOT_INIT:
            Debugf(DBG_SCOPE, "CatsMountCtrl::showComError Not initialized yet %s ResvSize = %d", res, resvSize);
            break;
        case RES_INVALID_MOTOR:
            Debugf(DBG_SCOPE, "CatsMountCtrl::showComError Invalid Motor %s ResvSize = %d", res, resvSize);
            break;
        case RES_INVALID_VALUE:
            Debugf(DBG_SCOPE, "CatsMountCtrl::showComError Invalid Value %s ResvSize = %d", res, resvSize);
            break;
        case RES_INVALID_STATUS:
            Debugf(DBG_SCOPE, "CatsMountCtrl::showComError Invalid Status %s ResvSize = %d", res, resvSize);
            break;
        default:
            Debugf(DBG_SCOPE, "CatsMountCtrl::showComError Unknown Response 0x%02x  ResvSize = %d", res[0], resvSize);
            break;
    }    
}
bool CatsMountCtrl::getVersion(char *buf, int buflen)
{
    uint8_t resvData[COM_BUF_SIZE];
    uint8_t cmd[2] = {CMD_GET_VER, STOP_CHAR};
    int resvSize;
    if(!sendAndResvCommand(cmd, 2, resvData, &resvSize)) return false;
    if(resvData[0] != RES_OK){
        showComResponse(resvData, resvSize);
        return false;
    }
    memcpy(buf, &resvData[1], MIN(resvSize-1, buflen));
    buf[buflen - 1] = '\0';
    return true;
}

bool CatsMountCtrl::getEncoderPos(int *posRa, int *posDec)
{
    uint8_t resvData[COM_BUF_SIZE];
    uint8_t cmd[2] = {CMD_GET_POS, STOP_CHAR};
    int resvSize;
    if(!sendAndResvCommand(cmd, 2, resvData, &resvSize)) return false;
    if(resvData[0] != RES_OK){
        showComResponse(resvData, resvSize);
        return false;
    }

    if(sscanf((char *)&resvData[1], "%d,%d", posRa, posDec) != 2){
        Debugf(DBG_SCOPE, "CatsMountCtrl::getEncoderPos Invalid response %s", resvData);
        return false;
    }
    return true;
}
bool CatsMountCtrl::setInitPos()
{
    if(!isConditionSet()) return false;
    double dec = mLatitude > 0 ? 90 : -90;
    double tjd = mJulianDay - 2440000.5;
    double theta = 0.671262 + 1.0027379094*tjd;

    double ra = 24.0*(theta - (double)((int)theta))+ mLongitude/15.0 + 6.0;
    while(ra >= 24.0) ra -= 24.0;
    while(ra < 0.0) ra += 24.0;
    Debugf(DBG_SCOPE, "Init Pos  = %fl %lf", ra, get_local_sidereal_time(mLongitude));
    return setRaDecWithEncReset(ra, dec, true);
}

bool CatsMountCtrl::setRaDec(double ra, double dec){//ra:hour  de:degree
    return setRaDecWithEncReset(ra, dec, false);
}

bool CatsMountCtrl::setRaDecWithEncReset(double ra, double dec, bool resetEnc){
    if(!isConditionSet()) {
        Debugf(DBG_SCOPE, "Condition Not Set 0x%x %d, %f %f %f %f, %f %f", &mPortFD, mPortFD, 
                                                                        mLatitude, mLongitude, mJulianDay, mUtcOffset, 
                                                                        mHourPerStepRa, mDegreePerStepDec);
        return false;
    }
    if(resetEnc){
        uint8_t cmd[2] = {CMD_INIT_POS, STOP_CHAR};
        uint8_t resvData[COM_BUF_SIZE];
        int resvSize;

        if(!sendAndResvCommand(cmd, 2, resvData, &resvSize))return false;
        if(resvData[0] != RES_OK){
            showComResponse(resvData, resvSize);
            return false;
        }
        mInitEncRa = mInitEncDec = 0;
    }
    else{
        if(!getEncoderPos(&mInitEncRa, &mInitEncDec)) return false;
    }
    correctRaDecRange(&ra, &dec);
    struct timeval tv;
    gettimeofday(&tv, NULL);
    mInitTime = (double)tv.tv_sec + (double)tv.tv_usec/1000000.0;
    mInitRa = ra;
    mInitDec = dec;
    return true;
}

bool CatsMountCtrl::isObserveEastFromWest(int encRa)
{
    //When initialized, Ra enc count become zero, and telescope is above the mount
    encRa *= mIsStepRaInv ? -1:1;
    return encRa <= 0;
}


bool CatsMountCtrl::getRaDec(double *ra, double *dec)
{
    if(!isConditionSet()) return false;

    if(!getEncoderPos(&mCurrentEncRa, &mCurrentEncDec)) return false;

    char tmp[128];
    sprintf(tmp, "EncPos = %d %d", mCurrentEncRa, mCurrentEncDec);
    Debug(DBG_SCOPE, tmp);


    double r = mInitRa + (mCurrentEncRa - mInitEncRa)*mHourPerStepRa; 
    double d = mInitDec + (mCurrentEncDec - mInitEncDec)*mDegreePerStepDec * ((!isObserveEastFromWest(mInitEncRa) && mInitEncDec != 0)? -1.0:1.0);
    struct timeval tv;
    gettimeofday(&tv, NULL);
    double currentTime = (double)tv.tv_sec + (double)tv.tv_usec/1000000.0;

    r += (currentTime - mInitTime)*ROT_HOUR_PER_SEC;//add earth's rotation

    correctRaDecRange(&r, &d);
    (*ra) = r;
    (*dec) = d;
    return true;
}
/**
 * arign range of ra and dec to 0 <= ra < 24 -90<= dec <= +90
 * ra should be in hour, dec shoud be in deg
 **/
void CatsMountCtrl::correctRaDecRange(double *ra, double *dec)
{
    double r = *ra;
    double d = *dec;
    while(d >= 270.0) d -= 360.0;
    while(d <= -270.0) d += 360.0;
    if(d > 90.0){
        d = 180.0 - d;
        r += 12.0;
    }
    else if(d < -90){
        d = -180.0 - d;
        r += 12.0;
    }

    while(r >= 24.0) r -= 24.0;
    while(r < 0.0) r += 24.0;

    (*ra) = r;
    (*dec) = d;
}

bool CatsMountCtrl::gotoTaregetPos(double ra, double dec)//ra:hour  de:degree
{
    if(mIsSlewing) return false;
    double currentRa, currentDec;
    getRaDec(&currentRa, &currentDec);
    bool fromWest = isObserveEastFromWest(mCurrentEncRa);

    correctRaDecRange(&ra, &dec);
    float raPos = (float)(ra - currentRa)*15.0;
    while(raPos <= -180.0) raPos += 360.0;
    while(raPos > 180.0) raPos -= 360.0;

    float decPos = (float)(dec - currentDec);
    decPos *= fromWest? -1.0:1.0;

    uint8_t cmd[COM_BUF_SIZE];
    uint8_t resvData[COM_BUF_SIZE];
    int resvSize;
    sprintf((char *)&cmd[0], "%c%3.8f,%3.8f%c",CMD_RUN_GOTO, raPos, decPos, STOP_CHAR);

    if(!sendAndResvCommand(cmd, strlen((char *)&cmd[0]), resvData, &resvSize)) return false;
    if(resvData[0] != RES_OK){
        showComResponse(resvData, resvSize);
        return false;
    }

    mIsSlewing = true;
    return true;
}

bool CatsMountCtrl::abort()
{
    if(!mIsSlewing) return true;
    uint8_t cmd[2] = {CMD_ABORT_GOTO, STOP_CHAR};
    uint8_t resvData[COM_BUF_SIZE];
    int resvSize;
    if(!sendAndResvCommand(cmd, 2, resvData, &resvSize))  return false;
    if(resvData[0] != RES_OK){
        showComResponse(resvData, resvSize);
        return false;
    }
    mIsSlewing = false;

    return true;
}
bool CatsMountCtrl::getStatus(MotorStatus *status)
{
    uint8_t resvData[COM_BUF_SIZE];
    int resvSize;
    uint8_t cmd[2] = {CMD_GET_STATUS, STOP_CHAR};
    if(!sendAndResvCommand(cmd, 2, resvData, &resvSize)) return false;
    if(resvData[0] != RES_OK){
        showComResponse(resvData, resvSize);
        return false;
    }
    (*status) = (MotorStatus)(resvData[1] - '0');
    return true;
}

bool CatsMountCtrl::guideAxis(bool isRa, bool toPlus, int durationMS)
{
    double speed = isRa? mGuideRateRa:mGuideRateDec;
    return moveAxis(isRa, speed*(toPlus?1.0:-1.0), durationMS);
}

bool CatsMountCtrl::moveAxis(bool isRa, bool toPlus)
{
    double speed;
    if(mSlewRate == SlewRate::SLEWRATE_GUIDE){
        speed = isRa? mGuideRateRa:mGuideRateDec;
    }
    else{
        speed = SLEW_RATES[mSlewRate];
    }
    speed *= toPlus? 1.0:-1.0;
    
    return moveAxis(isRa, speed, -1);
}
bool CatsMountCtrl::moveAxis(bool isRa, double speed, int durationMS)
{
    uint8_t resvData[COM_BUF_SIZE];
    uint8_t cmd[COM_BUF_SIZE];

    if(mSlewRate == SlewRate::SLEWRATE_MAX){
        snprintf((char *)(&cmd[0]), COM_BUF_SIZE, "%c%c%d%c", 
                        CMD_MAXSPEED_MOVE, 
                        isRa?AXIS_RA_CHAR:AXIS_DEC_CHAR, 
                        speed == 0 ? 0:(speed  > 0 ? 1:-1),
                        STOP_CHAR);
        int resvSize;
        if(!sendAndResvCommand(cmd, strlen((char *)&cmd[0]), resvData, &resvSize)) return false;
        if(resvData[0] != RES_OK){
            showComResponse(resvData, resvSize);
            return false;
        }
    }
    else{
        snprintf((char *)(&cmd[0]), COM_BUF_SIZE, "%c%c%3.5f,%d%c", 
                        CMD_MOVE, 
                        isRa?AXIS_RA_CHAR:AXIS_DEC_CHAR, 
                        speed,
                        durationMS, 
                        STOP_CHAR);
        int resvSize;
        if(!sendAndResvCommand(cmd, strlen((char *)&cmd[0]), resvData, &resvSize)) return false;
        if(resvData[0] != RES_OK){
            showComResponse(resvData, resvSize);
            return false;
        }
    }
    return true;
}
bool CatsMountCtrl::stopAxis(bool isRa)
{
    return moveAxis(isRa, 0, 0);
}

bool CatsMountCtrl::resetMount()
{
    uint8_t cmd[2] = {CMD_RESET, STOP_CHAR};
    if(!sendAndResvCommand(cmd, 2, nullptr, nullptr))  return false;

    return true;
}
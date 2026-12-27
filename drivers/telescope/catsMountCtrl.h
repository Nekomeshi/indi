#ifndef __CATS_MOUNT_CTRL_H__
#define __CATS_MOUNT_CTRL_H__

#include <time.h>
#include <string>
#include "inditelescope.h"



class CatsMountCtrl{

public:

    enum MotorStatus{
        MOTOR_STATUS_STOP = 0,
        MOTOR_STATUS_TRACKING,
        MOTOR_STATUS_SLEWING
    };
    enum SlewRate{
        SLEWRATE_GUIDE = 0,
        SLEWRATE_2X,
        SLEWRATE_4X,
        SLEWRATE_8X,
        SLEWRATE_16X,
        SLEWRATE_32X,
        SLEWRATE_64X,
        SLEWRATE_MAX,
        SLEWRATE_NUM        
    };

    CatsMountCtrl(std::string devName, int dbgScope);
    virtual ~CatsMountCtrl();

    void setPortFD(int portFD){
        mPortFD = portFD;
        // char *aa = (char *)calloc(128, sizeof(char));
        // sprintf(aa, "XXXXXXXXXXXXXXXXXXXxxaaa    portfd 0x%x %d %d", &mPortFD, mPortFD, portFD);
        // Debug(DBG_SCOPE,aa);
        // free(aa);
    }


    bool setInitPos();
    bool setRaDec(double ra, double dec);//degree plus/minus 90?
    bool getRaDec(double *ra, double *dec);

    void setLocation(float lat, float lon){
        mLatitude = lat;
        mLongitude = lon;
    }
    void getLocation(float *lat, float *lon){
        (*lat) = mLatitude;
        (*lon) = mLongitude;
    }
    void setTime(double julianday, double utc_offset){
        mJulianDay = julianday;
        mUtcOffset = utc_offset;
    }

    void setEncoderStep(int stepRa, bool isRaInv, int stepDec, bool isDecInv);
    void getEncoderStep(int *stepRa, bool *isRaInv, int *stepDec, bool *isDecInv){
        (*stepRa) = mStepRa;
        (*stepDec) = mStepDec;
        (*isRaInv) = mIsStepRaInv;
        (*isDecInv) = mIsStepDecInv;
    }
    bool isConditionSet(){
        if(mPortFD < 0){
            Debug(DBG_SCOPE,"Serial port not open");
            return false;
        }
        // if(mLatitude <= 720){
        //     Debug(DBG_SCOPE,"Invalid latitude");
        //     return false;
        // }
        // if(mLongitude <= 720){
        //     Debug(DBG_SCOPE,"Invalid longitude");
        //     return false;
        // }
        // if(mJulianDay < 0){
        //     Debug(DBG_SCOPE,"Invalid JulianDay");
        //     return false;
        // }
        // if(mUtcOffset<= -12){
        //     Debug(DBG_SCOPE,"Invalid UTC offset");
        //     return false;
        // }
        // if(mHourPerStepRa == 0.0){
        //     Debug(DBG_SCOPE,"Invalid Ra step");
        //     return false;
        // }
        // if(mDegreePerStepDec == 0.0){
        //     Debug(DBG_SCOPE,"Invalid Dec step");
        //     return false;
        // }
        return true;
    }
    bool getVersion(char *buf, int buflen);
    bool getEncoderPos(int *posRa, int *posDec);
    bool gotoTaregetPos(double ra, double dec);
    void onGoToReachedToTarget(){mIsSlewing = false;}
    bool abort();
    bool getStatus(MotorStatus *status);

    void setSlewRate(SlewRate rate){mSlewRate = rate;}
    double getGuideRate(bool isRa){return isRa ? mGuideRateRa : mGuideRateDec;}
    void setGuideRate(bool isRa, double rate){
        if(isRa){
            mGuideRateRa = rate;
        }
        else{
            mGuideRateDec = rate;
        }
    }
    bool moveAxis(bool isRa, bool toPlus);
    bool guideAxis(bool isRa, bool toPlus, int durationMS);
    bool stopAxis(bool isRa);


    void getFoV(double *width, double *height, double *rotFromNorth)
    {
        (*width) = mFoVWidth;
        (*height) = mFoVHeight;
        (*rotFromNorth) = mFoVRotFromNorth;
    }
    void setFoV(double width, double height, double rotFromNorth)
    {
        mFoVWidth = width;
        mFoVHeight = height;
        mFoVRotFromNorth = rotFromNorth;
    }

    bool resetMount();

    static void correctRaDecRange(double *ra, double *dec);

    static const char * const SLEW_RATE_NAME[];
    static const int SLEW_RATE_NAME_NUM;

private:
    static const double SLEW_RATES[];
    SlewRate    mSlewRate{SLEWRATE_16X};
    double mGuideRateRa{0.5};
    double mGuideRateDec{0.5};
    bool moveAxis(bool isRa, double speed, int durationMS);

    bool isObserveEastFromWest(int encRa);
    bool setRaDecWithEncReset(double ra, double dec, bool resetEnc);
    bool sendAndResvCommand(const uint8_t cmd[], int sendBytes, uint8_t *resvData, int *resvBytes);
    int mPortFD;
    double mInitTime;
    int mInitEncRa;
    int mInitEncDec;
    int mCurrentEncRa;
    int mCurrentEncDec;
    float mInitRa;
    float mInitDec;
    float mLatitude;
    float mLongitude;
    double mJulianDay;
    double mUtcOffset;

    double mHourPerStepRa;
    double mDegreePerStepDec;

    double mFoVWidth;
    double mFoVHeight;
    double mFoVRotFromNorth;

    int mStepRa;
    int mStepDec;
    bool mIsStepRaInv;
    bool mIsStepDecInv;

    std::string mDevName;
    void Debug(int priority, const char *msg);
    void Debugf(int priority, const char *msg, ...);

    bool mIsSlewing;
    uint32_t DBG_SCOPE;

    void showComResponse(uint8_t *res, int resvSize);

};


#endif

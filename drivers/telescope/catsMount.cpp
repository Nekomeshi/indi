/*
    INDI IOptron v3 Driver for firmware version 20171001 or later.

    Copyright (C) 2018 Jasem Mutlaq

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Lesser General Public
    License as published by the Free Software Foundation; either
    version 2.1 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Lesser General Public License for more details.

    You should have received a copy of the GNU Lesser General Public
    License along with this library; if not, write to the Free Software
    Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
*/

#include "catsMount.h"

#include "indicom.h"
#include "connectionplugins/connectionserial.h"


#include <libnova/transform.h>
#include <libnova/sidereal_time.h>

#include <memory>

#include <cmath>
#include <cstring>
#include <chrono>
#include <thread>



#define MOUNTINFO_TAB "Mount Info"
#define SW_ON 0
#define SW_OFF 1
#define RA_AXIS  0
#define DEC_AXIS 1


// We declare an auto pointer to CatsMount.
static std::unique_ptr<CatsMount> scope(new CatsMount());

// void fileout(char *msg){
//     FILE *fp;
//     fp = fopen("test.txt", "at");
//     fprintf(fp, msg);
//     fclose(fp);
// }

void ISGetProperties(const char *dev)
{
    scope->ISGetProperties(dev);
}

void ISNewSwitch(const char *dev, const char *name, ISState *states, char *names[], int n)
{
    scope->ISNewSwitch(dev, name, states, names, n);
}

void ISNewText(const char *dev, const char *name, char *texts[], char *names[], int n)
{
    scope->ISNewText(dev, name, texts, names, n);
}

void ISNewNumber(const char *dev, const char *name, double values[], char *names[], int n)
{
    scope->ISNewNumber(dev, name, values, names, n);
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
    scope->ISSnoopDevice(root);
}

/* Constructor */
CatsMount::CatsMount(): GI(this)
{
    mIsConnectedToTelescope = false;
    setVersion(0, 1);
    mTargetRa = 0.0;
    mTargetDec = 0.0;

    currentHemi = HEMI_NORTH;
    DBG_SCOPE = INDI::Logger::getInstance().addDebugLevel("Scope Verbose", "SCOPE");

    m_pCatsMountCtrl = new CatsMountCtrl(getDefaultName(), DBG_SCOPE);
    // SetTelescopeCapability(TELESCOPE_CAN_PARK | TELESCOPE_CAN_SYNC | TELESCOPE_CAN_GOTO | TELESCOPE_CAN_ABORT |
    //                        TELESCOPE_HAS_TIME | TELESCOPE_HAS_LOCATION | TELESCOPE_HAS_TRACK_MODE |
    //                        TELESCOPE_CAN_CONTROL_TRACK | TELESCOPE_HAS_TRACK_RATE | TELESCOPE_HAS_PIER_SIDE,
    //                        9);
    SetTelescopeCapability(TELESCOPE_CAN_SYNC | TELESCOPE_HAS_TIME | TELESCOPE_HAS_LOCATION//);
                         | TELESCOPE_CAN_GOTO | TELESCOPE_CAN_ABORT
                         ,CatsMountCtrl::SLEW_RATE_NAME_NUM);
}

CatsMount::~CatsMount()
{
    if(mIsConnectedToTelescope){
        serialConnection->Disconnect();
        serialConnection->Refresh();
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
    delete m_pCatsMountCtrl;
}

const char *CatsMount::getDefaultName()
{
    return "CatsMount";
}

bool CatsMount::initProperties()
{
    INDI::Telescope::initProperties();
    addDebugControl();

    // Slew Rates
    for(int i = 0;i < CatsMountCtrl::SLEW_RATE_NAME_NUM ;i++){
        snprintf(SlewRateSP[i].label, MAXINDILABEL, "%s", CatsMountCtrl::SLEW_RATE_NAME[i]);
    }
    SlewRateSP.reset();
//    IUResetSwitch(&SlewRateSP);
    //16x is the default
    SlewRateSP[CatsMountCtrl::SlewRate::SLEWRATE_16X].setState(ISS_ON);


    /* Firmware */
    IUFillText(&FirmwareT[0], "Version", "", "NoInfo");
    IUFillTextVector(&FirmwareTP, FirmwareT, 1, getDeviceName(), "FW_INFO", "Firmware Info", 
            MOUNTINFO_TAB, IP_RO, 0, IPS_IDLE);

    /* Raw Encoder Pos*/
    IUFillNumber(&RawEncoderPosN[AXIS_RA], "RAW_RA_ENC_POS", "Ra", "%g", 100, 2000000, 1, 9000);
    IUFillNumber(&RawEncoderPosN[AXIS_DE], "RAW_DEC_ENC_POS", "Dec", "%g", 100, 2000000, 1, 8000);
    IUFillNumberVector(&RawEncoderPosNP, RawEncoderPosN, 2, getDeviceName(), "RAW_ENC_POS", "Raw Enc Pos", 
            MOUNTINFO_TAB, IP_RO, 0, IPS_IDLE);
    /* Raw Encoder Pos Update */
    IUFillSwitch(&RawEncoderPosUpdateS[0], "Update", "", ISS_OFF);
    IUFillSwitchVector(&RawEncoderPosUpdateSP, RawEncoderPosUpdateS, 1, getDeviceName(), "RAW_ENC_POS_UPDATE", "Enc Pos Update", 
            MOUNTINFO_TAB, IP_WO, ISR_ATMOST1, 0, IPS_IDLE);



    /* Encoder Step */
    IUFillNumber(&EncoderStepN[AXIS_RA], "RA_ENC_STEP", "Ra", "%g", 1000, 200000, 1, 9000);
    IUFillNumber(&EncoderStepN[AXIS_DE], "DEC_ENC_STEP", "Dec", "%g", 1000, 200000, 1, 8000);
    IUFillNumberVector(&EncoderStepNP, EncoderStepN, 2, getDeviceName(), "ENC_STEP", "Enc Step", 
            MOUNTINFO_TAB, IP_RW, 0, IPS_IDLE);
    /* Encoder Direction */
    IUFillSwitch(&EncoderStepRaInvS[SW_ON], "On", "", ISS_OFF);
    IUFillSwitch(&EncoderStepRaInvS[SW_OFF], "Off", "", ISS_ON);
    IUFillSwitchVector(&EncoderStepRaInvSP, EncoderStepRaInvS, 2, getDeviceName(), "ENC_STEP_RA_INV", "Inv Enc(RA)", 
            MOUNTINFO_TAB, IP_RW, ISR_ATMOST1, 0, IPS_IDLE);
    IUFillSwitch(&EncoderStepDecInvS[SW_ON], "On", "", ISS_ON);
    IUFillSwitch(&EncoderStepDecInvS[SW_OFF], "Off", "", ISS_OFF);
    IUFillSwitchVector(&EncoderStepDecInvSP, EncoderStepDecInvS, 2, getDeviceName(), "ENC_STEP_DEC_INV", "Inv Enc(REC)", 
            MOUNTINFO_TAB, IP_RW, ISR_ATMOST1, 0, IPS_IDLE);

    /* Reset Mount*/
    IUFillSwitch(&ResetMountS[SW_ON], "Reset", "", ISS_OFF);
    IUFillSwitchVector(&ResetMountSP, ResetMountS, 1, getDeviceName(), "RESET_MOUNT", "Reset mount", 
            MOUNTINFO_TAB, IP_WO, ISR_1OFMANY, 0, IPS_IDLE);

    /* Encoder Direction */


    IUFillSwitch(&InitPositionS[SW_ON], "Init", "", ISS_OFF);
    IUFillSwitchVector(&InitPositionSP, InitPositionS, 1, getDeviceName(), "INIT_POS", "Pos Initialize", 
            MOUNTINFO_TAB, IP_WO, ISR_1OFMANY, 0, IPS_IDLE);


    /* Hemisphere */
    IUFillSwitch(&HemisphereS[HEMI_SOUTH], "South", "", currentHemi == HEMI_NORTH ? ISS_OFF:ISS_ON);
    IUFillSwitch(&HemisphereS[HEMI_NORTH], "North", "", currentHemi == HEMI_NORTH ? ISS_ON:ISS_OFF);
    IUFillSwitchVector(&HemisphereSP, HemisphereS, 2, getDeviceName(), "HEMISPHERE", "Hemisphere", MOUNTINFO_TAB, IP_RO,
                       ISR_1OFMANY, 0, IPS_IDLE);

    /* FoV */
    IUFillNumber(&FovN[FOV_WIDTH], "FOV_WIDTH", "Width", "%g", -1, 180, 1, 30);// Negative value means unknown
    IUFillNumber(&FovN[FOV_HEIGHT], "FOV_HEIGHT", "Height", "%g", -1, 180, 1, 20);
    IUFillNumber(&FovN[FOV_ROT], "ORIENTATION", "Orientation", "%g", -360, 360, 1, 0);//East is Zero, To North:+  To South:- 
    IUFillNumberVector(&FovNP, FovN, 3, getDeviceName(), "FIELD_OF_VIEW", "FOV", 
            MOUNTINFO_TAB, IP_RW, 0, IPS_IDLE);


    TrackState = SCOPE_IDLE;

    addAuxControls();

    //Load & apply saved config data.
    double longitude = 0, latitude = 90;
    if(IUGetConfigNumber(getDeviceName(), "GEOGRAPHIC_COORD", "LONG", &longitude)  == 0 && 
        IUGetConfigNumber(getDeviceName(), "GEOGRAPHIC_COORD", "LAT", &latitude) == 0 ){
        m_pCatsMountCtrl->setLocation(latitude, longitude);
    }

    double raStep = 9001, decStep = 8001;
    ISState issRa = ISS_OFF, issDec = ISS_ON;
    IUGetConfigNumber(getDeviceName(), "ENC_STEP", "RA_ENC_STEP", &raStep);
    IUGetConfigNumber(getDeviceName(), "ENC_STEP", "DEC_ENC_STEP", &decStep) ;
    IUGetConfigSwitch(getDeviceName(), "ENC_STEP_RA_INV", "On", &issRa);
    IUGetConfigSwitch(getDeviceName(), "ENC_STEP_DEC_INV", "On", &issDec);
    m_pCatsMountCtrl->setEncoderStep((int)(raStep+0.5), issRa == ISS_ON, (int)(decStep + 0.5), issDec == ISS_ON);


    /* How fast do we guide compared to sidereal rate */
    IUFillNumber(&GuideRateN[0], "RA_GUIDE_RATE", "x Sidereal", "%g", 0.01,0.99, 0.01, 0.5);
    IUFillNumber(&GuideRateN[1], "DE_GUIDE_RATE", "x Sidereal", "%g", 0.01, 0.99, 0.01, 0.5);
    IUFillNumberVector(&GuideRateNP, GuideRateN, 2, getDeviceName(), "GUIDE_RATE", "Guiding Rate", MOTION_TAB, IP_RW, 0,
                       IPS_IDLE);

    setDriverInterface(getDriverInterface() | GUIDER_INTERFACE);
    GI::initProperties(MOTION_TAB);

    return true;
}


bool CatsMount::saveConfigItems(FILE *fp)
{
    DEBUG(DBG_SCOPE, "CatsMount::saveConfigItems");

    IUSaveConfigSwitch(fp, &EncoderStepRaInvSP);
    IUSaveConfigSwitch(fp, &EncoderStepDecInvSP);
    IUSaveConfigNumber(fp, &EncoderStepNP);

    return INDI::Telescope::saveConfigItems(fp);
}


bool CatsMount::updateProperties()
{
//        fileout("updateproperties\n");

    INDI::Telescope::updateProperties();
    GI::updateProperties();

    DEBUG(DBG_SCOPE, "CatsMount::updatePropaties");


    if (isConnected())
    {
//        defineNumber(&GuideNSNP);
//        defineNumber(&GuideWENP);
        defineProperty(&GuideRateNP);

        defineProperty(&FirmwareTP);
        defineProperty(&EncoderStepNP);
        defineProperty(&RawEncoderPosNP);
        defineProperty(&RawEncoderPosUpdateSP);
        defineProperty(&EncoderStepRaInvSP);
        defineProperty(&EncoderStepDecInvSP);
        defineProperty(&HemisphereSP);
        defineProperty(&ResetMountSP);
        defineProperty(&InitPositionSP);
        defineProperty(&FovNP);
        getStartupData();

    }
    else
    {
//        deleteProperty(GuideNSNP.getName());
//        deleteProperty(GuideWENP.getName());
        deleteProperty(GuideRateNP.name);

        deleteProperty(FirmwareTP.name);
        deleteProperty(EncoderStepNP.name);
        deleteProperty(RawEncoderPosNP.name);
        deleteProperty(RawEncoderPosUpdateSP.name);

        deleteProperty(EncoderStepRaInvSP.name);
        deleteProperty(EncoderStepDecInvSP.name);
        deleteProperty(InitPositionSP.name);
        deleteProperty(ResetMountSP.name);

        deleteProperty(HemisphereSP.name);
        deleteProperty(FovNP.name);
    }

    return true;
}

void CatsMount::getStartupData()
{
//        fileout("getstartupdata\n");

    //Get firmwaer info;
    char buf[18];
    LOG_DEBUG("Getting firmware data...");
    if (m_pCatsMountCtrl->getVersion(buf, 18)){
        IUSaveText(&FirmwareT[0], buf);
        FirmwareTP.s = IPS_OK;
        IDSetText(&FirmwareTP, nullptr);
    }

    //Get Encoder Step Info
    int stepRa, stepDec;
    bool isRaInv, isDecInv;
    m_pCatsMountCtrl->getEncoderStep(&stepRa, &isRaInv, &stepDec, &isDecInv);
    DEBUGF(DBG_SCOPE, "CatsMount::getStartupData. Current step info = %d %d %d %d", stepRa, isRaInv, stepDec, isDecInv);

    EncoderStepN[AXIS_RA].value = stepRa;
    EncoderStepN[AXIS_DE].value = stepDec;
    IDSetNumber(&EncoderStepNP, nullptr);

    EncoderStepRaInvS[SW_ON].s = isRaInv ? ISS_ON:ISS_OFF;
    IDSetSwitch(&EncoderStepRaInvSP, nullptr);
    EncoderStepDecInvS[SW_ON].s = isDecInv ? ISS_ON:ISS_OFF;
    IDSetSwitch(&EncoderStepDecInvSP, nullptr);

    //Get location info
    float longitude = 0, latitude = 0;
    m_pCatsMountCtrl->getLocation(&latitude, &longitude);

    LocationNP[LOCATION_LATITUDE].setValue(latitude);
    LocationNP[LOCATION_LONGITUDE].setValue(longitude);
    LocationNP.setState(IPS_OK);
    LocationNP.apply();

    DEBUGF(DBG_SCOPE, " getStartupData long %lf lat %lf", longitude, latitude);

    LOG_DEBUG("Getting guiding rate...");
    GuideRateN[RA_AXIS].value = m_pCatsMountCtrl->getGuideRate(true);
    GuideRateN[DEC_AXIS].value = m_pCatsMountCtrl->getGuideRate(false);
    GuideRateNP.s = IPS_OK;
    IDSetNumber(&GuideRateNP, nullptr);
}

bool CatsMount::ISNewNumber(const char *dev, const char *name, double values[], char *names[], int n)
{
//        fileout("isnewnumber\n");

    if (dev != nullptr && strcmp(dev, getDeviceName()) == 0)
    {
        DEBUGF(DBG_SCOPE, "CatsMount::ISNewNumber dev = %s name = %s", dev, name);

        if (!strcmp(name, EncoderStepNP.name))
        {
            IUUpdateNumber(&EncoderStepNP, values, names, n);
            int stepRa, stepDec;
            bool isRaInv, isDecInv;
            m_pCatsMountCtrl->getEncoderStep(&stepRa, &isRaInv, &stepDec, &isDecInv);
            stepRa = EncoderStepN[AXIS_RA].value;
            stepDec = EncoderStepN[AXIS_DE].value;
            DEBUGF(DBG_SCOPE, "CatsMount::ISNewNumber dev = %s name = %s %d %d", dev, name, stepRa, stepDec);
            m_pCatsMountCtrl->setEncoderStep(stepRa, isRaInv, stepDec, isDecInv);
            EncoderStepNP.s = IPS_OK;
            IDSetNumber(&EncoderStepNP, nullptr);

            return true;
        } 
        if (!strcmp(name, FovNP.name))
        {
            IUUpdateNumber(&FovNP, values, names, n);

            DEBUGF(DBG_SCOPE, "FOV %lf %lf %lf", FovN[FOV_WIDTH].value, FovN[FOV_HEIGHT].value, FovN[FOV_ROT].value);

            m_pCatsMountCtrl->setFoV(FovN[FOV_WIDTH].value, FovN[FOV_HEIGHT].value, FovN[FOV_ROT].value);
            FovNP.s = IPS_OK;
            IDSetNumber(&FovNP, nullptr);


            return true;
        }
        if (!strcmp(name, GuideNSNP.getName()) || !strcmp(name, GuideWENP.getName()))
        {
             GI::processNumber(dev, name, values, names, n);
            return true;
        }
                // Guiding Rate
        if (!strcmp(name, GuideRateNP.name))
        {
            IUUpdateNumber(&GuideRateNP, values, names, n);
            m_pCatsMountCtrl->setGuideRate(true, GuideRateN[RA_AXIS].value);
            m_pCatsMountCtrl->setGuideRate(false, GuideRateN[DEC_AXIS].value);
            GuideRateNP.s = IPS_OK;
            IDSetNumber(&GuideRateNP, nullptr);

            return true;
        }


    }
    LOGF_INFO("CatsMount::ISNewNumber dev = %s name = %s", dev, name);

    return INDI::Telescope::ISNewNumber(dev, name, values, names, n);
}

bool CatsMount::ISNewSwitch(const char *dev, const char *name, ISState *states, char *names[], int n)
{
//        fileout("isnewswitch\n");

    if (!strcmp(getDeviceName(), dev))
    {
        if (!strcmp(name, RawEncoderPosUpdateSP.name)){
            RawEncoderPosUpdateS[0].s = ISS_OFF;
            RawEncoderPosUpdateSP.s = IPS_OK;
            IDSetSwitch(&RawEncoderPosUpdateSP, nullptr);
            int ra, dec;
            if(m_pCatsMountCtrl->getEncoderPos(&ra, &dec)){
                RawEncoderPosN[AXIS_RA].value = ra;
                RawEncoderPosN[AXIS_DE].value = dec;
                IDSetNumber(&RawEncoderPosNP, nullptr);
            }
            else{
                RawEncoderPosN[AXIS_RA].value = INT32_MIN;
                RawEncoderPosN[AXIS_DE].value = INT32_MIN;
                IDSetNumber(&RawEncoderPosNP, nullptr);
            }

            return true;
        }
        if (!strcmp(name, InitPositionSP.name))
        {
            m_pCatsMountCtrl->setInitPos();
            InitPositionS[SW_ON].s = ISS_OFF;
            InitPositionSP.s = IPS_OK;
            IDSetSwitch(&InitPositionSP, nullptr);
            return true;
        }
        if (!strcmp(name, ResetMountSP.name))
        {
            m_pCatsMountCtrl->setInitPos();
            InitPositionS[SW_ON].s = ISS_OFF;
            InitPositionSP.s = IPS_OK;
            IDSetSwitch(&InitPositionSP, nullptr);
            m_pCatsMountCtrl->resetMount();
            return true;
        }



        /*******************************************************
         * Encoder Direction
        *******************************************************/
        if (!strcmp(name, EncoderStepRaInvSP.name))
        {
            int stepRa, stepDec;
            bool isRaInv, isDecInv;
            m_pCatsMountCtrl->getEncoderStep(&stepRa, &isRaInv, &stepDec, &isDecInv);

            IUUpdateSwitch(&EncoderStepRaInvSP, states, names, n);
            isRaInv = EncoderStepRaInvS[SW_ON].s == ISS_ON;
            m_pCatsMountCtrl->setEncoderStep(stepRa, isRaInv, stepDec, isDecInv);
            EncoderStepRaInvSP.s = IPS_OK;
            IDSetSwitch(&EncoderStepRaInvSP, nullptr);
            return true;
        }
        if (!strcmp(name, EncoderStepDecInvSP.name))
        {
            int stepRa, stepDec;
            bool isRaInv, isDecInv;
            m_pCatsMountCtrl->getEncoderStep(&stepRa, &isRaInv, &stepDec, &isDecInv);

            IUUpdateSwitch(&EncoderStepDecInvSP, states, names, n);
            isDecInv = EncoderStepDecInvS[SW_ON].s == ISS_ON;
            m_pCatsMountCtrl->setEncoderStep(stepRa, isRaInv, stepDec, isDecInv);
            EncoderStepDecInvSP.s = IPS_OK;
            IDSetSwitch(&EncoderStepDecInvSP, nullptr);
            return true;
        }

    }

    return INDI::Telescope::ISNewSwitch(dev, name, states, names, n);
}

bool CatsMount::ReadScopeStatus()
{
    double ra, dec;
    if(!m_pCatsMountCtrl->getRaDec(&ra, &dec)) return false;

    m_pCatsMountCtrl->correctRaDecRange(&ra, &dec);
    LOGF_INFO("Ra = %f, Dec = %f", ra, dec);

    if (IUFindOnSwitchIndex(&HemisphereSP) != currentHemi)
    {
        IUResetSwitch(&HemisphereSP);
        HemisphereS[currentHemi].s = ISS_ON;
        IDSetSwitch(&HemisphereSP, nullptr);
    }

    double fovW, fovH, fovRot;
    m_pCatsMountCtrl->getFoV(&fovW, &fovH, &fovRot);
    if (FovN[FOV_WIDTH].value != fovW || FovN[FOV_HEIGHT].value != fovH || FovN[FOV_ROT].value != fovRot)
    {

        DEBUGF(DBG_SCOPE, "FOV %lf %lf %lf", fovW, fovH, fovRot);

        FovN[FOV_WIDTH].value = fovW;
        FovN[FOV_HEIGHT].value = fovH;
        FovN[FOV_ROT].value = fovRot;
        IDSetNumber(&FovNP, nullptr);
    }

    LOGF_INFO("Track State = %d", TrackState);

    switch(TrackState){
        case SCOPE_IDLE:
        TrackState = SCOPE_TRACKING;
        break;
        case SCOPE_TRACKING:
        break;
        case SCOPE_SLEWING:
        {
            CatsMountCtrl::MotorStatus status;
            if(!m_pCatsMountCtrl->getStatus(&status)) break;
            LOGF_INFO("getstatus = %d", status);
            if(status != CatsMountCtrl::MotorStatus::MOTOR_STATUS_SLEWING){
                m_pCatsMountCtrl->onGoToReachedToTarget();
                float diffRa = (ra - mTargetRa)*15.0;
                while(diffRa < -180.0) diffRa += 360.0;
                while(diffRa > 180.0) diffRa -= 360.0;

                if(fabs(diffRa) < POS_TOLERANCE_DEG && fabs(dec - mTargetDec) < POS_TOLERANCE_DEG){
                    LOG_INFO("GOTO completed");
                    TrackState = SCOPE_TRACKING;
                }
                else{
                    LOGF_INFO("Slewing Completed but not enough! Terget(%f, %f) <- (%f, %f)", mTargetRa, mTargetDec, ra, dec);
                    Goto(mTargetRa, mTargetDec);
                }
            }
        }
        break;
        default:
            DEBUGF(DBG_SCOPE, "Unsupported status %d", TrackState);
            break;
    }
    NewRaDec(ra, dec);
    return true;
}


bool CatsMount::Sync(double ra, double de)//ra:hour  de:degree
{
    DEBUGF(DBG_SCOPE, "CatsMount::Sync ra = %lf dec = %lf", ra, de);
    m_pCatsMountCtrl->correctRaDecRange(&ra, &de);
    if(!m_pCatsMountCtrl->setRaDec(ra, de)) return false;
    
    NewRaDec(ra, de);
    return true;
}

bool CatsMount::Handshake()
{
    if (getActiveConnection() == serialConnection){
        int portfd =  serialConnection->getPortFD();
        DEBUGF(DBG_SCOPE, "CatsMount::Handshake PortFD = %s %d", serialConnection->port(),portfd);
        m_pCatsMountCtrl->setPortFD(portfd);
    }
    else
    {
        DEBUG(DBG_SCOPE, "SerialPortName = NULL");
    }

    return true;
}

bool CatsMount::updateTime(ln_date *utc, double utc_offset)
{
//    fileout("updetime\n");
    struct tm t = {};
    t.tm_year = utc->years - 1900;
    t.tm_mon = utc->months -1;
    t.tm_mday = utc->days;
    t.tm_hour = utc->hours;
    t.tm_min = utc->minutes;
    t.tm_sec = (int)utc->seconds;

    time_t tt = mktime(&t) + (long)(utc_offset*3600.0 + 0.5);// utc->localtime
    //stime will be obsoleted.
//    stime(&tt);//set time got from Client
    struct timespec ts = {};
    ts.tv_sec = tt;
    clock_settime(CLOCK_REALTIME, &ts);

    DEBUGF(DBG_SCOPE, "  CatsMount::updateTime julian day = %lf offset = %lf", ln_get_julian_day(utc), utc_offset*15);
    time(&tt);
    struct tm *gmt = gmtime(&tt);
    DEBUGF(DBG_SCOPE, "  %d/%d/%d %d:%d:%f", utc->years, utc->months, utc->days, utc->hours, utc->minutes, utc->seconds);

    ln_date ct;
    ct.years = gmt->tm_year + 1900;
    ct.months = gmt->tm_mon + 1;
    ct.days = gmt->tm_mday;
    ct.hours = gmt->tm_hour;
    ct.minutes = gmt->tm_min;
    ct.seconds = (double)gmt->tm_sec;

    m_pCatsMountCtrl->setTime(ln_get_julian_day(&ct), utc_offset);

    DEBUGF(DBG_SCOPE, "  CatsMount::updateTime julian day = %lf offset = %lf", ln_get_julian_day(&ct), utc_offset*15);

    return true;
}

bool CatsMount::updateLocation(double latitude, double longitude, double elevation)
{
//    fileout("updatelocation\n");
    INDI_UNUSED(elevation);
    DEBUGF(DBG_SCOPE, "  CatsMount::updateLocation latitude = %lf longitude = %lf", latitude, longitude);

    if (longitude > 180){
        longitude -= 360;
    }
    m_pCatsMountCtrl->setLocation(latitude, longitude);
    return true;
}

void CatsMount::TimerHit()
{

//    fileout("timerhit\n");

    DEBUG(DBG_SCOPE, "  CatsMount::TimerHit");
    INDI::Telescope::TimerHit();

    if(!mIsConnectedToTelescope && m_pCatsMountCtrl->isConditionSet()){
//            fileout("disconnect");

        serialConnection->Disconnect();
//    fileout("refresh");
        serialConnection->Refresh();
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
//    fileout("connect");

        if (!serialConnection->Connect())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
            if (!serialConnection->Connect())
            {
                DEBUG(DBG_SCOPE, "CatsMount::TimerHit   Can not connect to NJP");
                return ;
            }
        }

        getStartupData();
        m_pCatsMountCtrl->setInitPos();
        mIsConnectedToTelescope = true;
    }
//    fileout("readscopestatus1\n");

    ReadScopeStatus();
//    fileout("readscopestatus2\n");
}



bool CatsMount::Goto(double ra, double dec)//ra:hour  de:degree
{
    LOGF_INFO("CatsMount::Goto = %lf name = %lf", ra, dec);
    m_pCatsMountCtrl->correctRaDecRange(&ra, &dec);


    CatsMountCtrl::MotorStatus status;
    if(!m_pCatsMountCtrl->getStatus(&status)){
        LOG_INFO("Can not receive status");
        return false;        
    }
    if(status == CatsMountCtrl::MotorStatus::MOTOR_STATUS_SLEWING && !m_pCatsMountCtrl->abort()){ 
        LOG_INFO("Can not abort while slewing");
        return false;
    }
    mTargetRa  = ra;
    mTargetDec = dec;
    if(!m_pCatsMountCtrl->gotoTaregetPos(ra, dec)){
        LOG_INFO("Can not start GoTo");
        return false;
    }
    char RAStr[64] = {0}, DecStr[64] = {0};

    fs_sexa(RAStr, mTargetRa, 2, 3600);
    fs_sexa(DecStr,mTargetDec, 2, 3600);

    TrackState = SCOPE_SLEWING;

    LOGF_INFO("Slewing to RA: %s - DEC: %s", RAStr, DecStr);
    return true;
}

bool CatsMount::Abort()
{
    if(TrackState == SCOPE_SLEWING){
        return m_pCatsMountCtrl->abort();
    }
    return true;
}


void CatsMount::debugTriggered([[maybe_unused]]bool enable)
{
    // driver->setDebug(enable);
}


void CatsMount::simulationTriggered([[maybe_unused]]bool enable)
{
    // driver->setSimulation(enable);
}



IPState CatsMount::GuideNorth(uint32_t ms)
{
    LOGF_INFO("CatsMount::GuideNorth time = %d ms", ms);
    bool rc = m_pCatsMountCtrl->guideAxis(false, true, ms);
    return (rc ? IPS_OK : IPS_ALERT);
}

IPState CatsMount::GuideSouth(uint32_t ms)
{
    LOGF_INFO("CatsMount::GuideSouth time = %d ms", ms);
    bool rc = m_pCatsMountCtrl->guideAxis(false, false, ms);
    return (rc ? IPS_OK : IPS_ALERT);
}

IPState CatsMount::GuideEast(uint32_t ms)
{
    LOGF_INFO("CatsMount::GuideEast time = %d ms", ms);
    bool rc = m_pCatsMountCtrl->guideAxis(true, false, ms);
    return (rc ? IPS_OK : IPS_ALERT);
}

IPState CatsMount::GuideWest(uint32_t ms)
{
    LOGF_INFO("CatsMount::GuideWest time = %d ms", ms);
    bool rc = m_pCatsMountCtrl->guideAxis(true, true, ms);
    return (rc ? IPS_OK : IPS_ALERT);
}


bool CatsMount::MoveNS(INDI_DIR_NS dir, TelescopeMotionCommand command)
{
    LOGF_INFO("CatsMount::MoveNS dir = %d command = %d", dir, command);

    bool rc = false;    
    switch (command)
    {
        case MOTION_START:
            rc = m_pCatsMountCtrl->moveAxis(false, dir == DIRECTION_NORTH);
            break;

        case MOTION_STOP:
            rc = m_pCatsMountCtrl->stopAxis(false);
            break;
    }

    return rc;
}

bool CatsMount::MoveWE(INDI_DIR_WE dir, TelescopeMotionCommand command)
{
    LOGF_INFO("CatsMount::MoveWE dir = %d command = %d", dir, command);
    bool rc = false;    
    switch (command)
    {
        case MOTION_START:
            rc = m_pCatsMountCtrl->moveAxis(true, dir == DIRECTION_WEST);
            break;

        case MOTION_STOP:
            rc = m_pCatsMountCtrl->stopAxis(true);
            break;
    }

    return rc;
}

bool CatsMount::SetSlewRate(int index)
{
    m_pCatsMountCtrl->setSlewRate((CatsMountCtrl::SlewRate) index);
    return true;
}



//Not used for a while.......


















/*

bool CatsMount::Park()
{
    return true;

// #if 0
//     if (firmwareInfo.Model.find("CEM") == std::string::npos &&
//             firmwareInfo.Model.find("iEQ45 Pro") == std::string::npos &&
//             firmwareInfo.Model.find("iEQ35") == std::string::npos)
//     {
//         LOG_ERROR("Parking is not supported in this mount model.");
//         return false;
//     }

//     targetRA  = GetAxis1Park();
//     targetDEC = GetAxis2Park();

//     if (driver->setRA(targetRA) == false || driver->setDE(targetDEC) == false)
//     {
//         LOG_ERROR("Error setting RA/DEC.");
//         return false;
//     }

//     bool rc = false;
//     if (IUFindOnSwitchIndex(&SlewModeSP) == IOP_CW_NORMAL)
//         rc = driver->slewNormal();
//     else
//         rc = driver->slewCWUp();

//     if (rc == false)
//     {
//         LOG_ERROR("Failed to slew tp parking position.");
//         return false;
//     }

//     char RAStr[64] = {0}, DecStr[64] = {0};
//     fs_sexa(RAStr, targetRA, 2, 3600);
//     fs_sexa(DecStr, targetDEC, 2, 3600);

//     TrackState = SCOPE_PARKING;
//     LOGF_INFO("Telescope parking in progress to RA: %s DEC: %s", RAStr, DecStr);

//     return true;
// #endif

//     if (firmwareInfo.Model.find("CEM") == std::string::npos &&
//             firmwareInfo.Model.find("iEQ45 Pro") == std::string::npos &&
//             firmwareInfo.Model.find("iEQ35") == std::string::npos)
//     {
//         LOG_ERROR("Parking is not supported in this mount model.");
//         return false;
//     }

//     double parkAz  = GetAxis1Park();
//     double parkAlt = GetAxis2Park();

//     char AzStr[16], AltStr[16];
//     fs_sexa(AzStr, parkAz, 2, 3600);
//     fs_sexa(AltStr, parkAlt, 2, 3600);
//     LOGF_DEBUG("Parking to Az (%s) Alt (%s)...", AzStr, AltStr);

//     ln_lnlat_posn observer;
//     observer.lat = LocationN[LOCATION_LATITUDE].value;
//     observer.lng = LocationN[LOCATION_LONGITUDE].value;
//     if (observer.lng > 180)
//         observer.lng -= 360;

//     ln_hrz_posn horizontalPos;
//     // Libnova south = 0, west = 90, north = 180, east = 270

//     horizontalPos.az = parkAz + 180;
//     if (horizontalPos.az > 360)
//         horizontalPos.az -= 360;
//     horizontalPos.alt = parkAlt;

//     ln_equ_posn equatorialPos;

//     ln_get_equ_from_hrz(&horizontalPos, &observer, ln_get_julian_from_sys(), &equatorialPos);

//     if (Goto(equatorialPos.ra / 15.0, equatorialPos.dec))
//     {
//         TrackState = SCOPE_PARKING;
//         LOG_INFO("Parking is in progress...");

//         return true;
//     }
//     else
//         return false;
}

bool CatsMount::UnPark()
{
    return true;
    // if (firmwareInfo.Model.find("CEM") == std::string::npos &&
    //         firmwareInfo.Model.find("iEQ45 Pro") == std::string::npos &&
    //         firmwareInfo.Model.find("iEQ35") == std::string::npos)
    // {
    //     LOG_ERROR("Unparking is not supported in this mount model.");
    //     return false;
    // }

    // if (driver->unpark())
    // {
    //     SetParked(false);
    //     TrackState = SCOPE_IDLE;
    //     return true;
    // }
    // else
    //     return false;
}

bool CatsMount::SetSlewRate(int index)
{
    // IOP_SLEW_RATE rate = (IOP_SLEW_RATE) (index + 1);
    // return driver->setSlewRate(rate);
    return true;
}

bool CatsMount::SetCurrentPark()
{
    // ln_hrz_posn horizontalPos;
    // // Libnova south = 0, west = 90, north = 180, east = 270

    // ln_lnlat_posn observer;
    // observer.lat = LocationN[LOCATION_LATITUDE].value;
    // observer.lng = LocationN[LOCATION_LONGITUDE].value;
    // if (observer.lng > 180)
    //     observer.lng -= 360;

    // ln_equ_posn equatorialPos;
    // equatorialPos.ra  = currentRA * 15;
    // equatorialPos.dec = currentDEC;
    // ln_get_hrz_from_equ(&equatorialPos, &observer, ln_get_julian_from_sys(), &horizontalPos);

    // double parkAZ = horizontalPos.az - 180;
    // if (parkAZ < 0)
    //     parkAZ += 360;
    // double parkAlt = horizontalPos.alt;

    // char AzStr[16], AltStr[16];
    // fs_sexa(AzStr, parkAZ, 2, 3600);
    // fs_sexa(AltStr, parkAlt, 2, 3600);

    // LOGF_DEBUG("Setting current parking position to coordinates Az (%s) Alt (%s)...", AzStr,
    //            AltStr);

    // SetAxis1Park(parkAZ);
    // SetAxis2Park(parkAlt);

    return true;
}

bool CatsMount::SetDefaultPark()
{
    // // By defualt azimuth 0
    // SetAxis1Park(0);

    // // Altitude = latitude of observer
    // SetAxis2Park(LocationN[LOCATION_LATITUDE].value);

    return true;
}

bool CatsMount::SetTrackMode(uint8_t mode)
{
    // IOP_TRACK_RATE rate = static_cast<IOP_TRACK_RATE>(mode);

    // if (driver->setTrackMode(rate))
    //     return true;

    return false;
}

bool CatsMount::SetTrackRate(double raRate, double deRate)
{
    INDI_UNUSED(deRate);

    // Convert to arcsecs/s to rate
    // double ieqRARate = raRate / TRACKRATE_SIDEREAL;

    // if (ieqRARate < 0.1 || ieqRARate > 1.9)
    // {
    //     LOG_ERROR("Rate is outside permitted limits of 0.1 to 1.9 sidereal rate (1.504 to 28.578 arcsecs/s)");
    //     return false;
    // }


    // if (driver->setCustomRATrackRate(ieqRARate))
    //     return true;

    return false;
}

bool CatsMount::SetTrackEnabled(bool enabled)
{
    // if (enabled)
    // {
    //     // If we are engaging tracking, let us first set tracking mode, and if we have custom mode, then tracking rate.
    //     // NOTE: Is this the correct order? or should tracking be switched on first before making these changes? Need to test.
    //     SetTrackMode(IUFindOnSwitchIndex(&TrackModeSP));
    //     if (TrackModeS[TR_CUSTOM].s == ISS_ON)
    //         SetTrackRate(TrackRateN[AXIS_RA].value, TrackRateN[AXIS_DE].value);
    // }

    // return driver->setTrackEnabled(enabled);
    return true;
}
*/
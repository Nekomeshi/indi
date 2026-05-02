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

#pragma once

#include <memory>

#include "indiguiderinterface.h"
#include "inditelescope.h"
#include "catsMountCtrl.h"
typedef enum { HEMI_SOUTH, HEMI_NORTH } CATS_HEMISPHERE;
typedef enum {FOV_WIDTH,FOV_HEIGHT, FOV_ROT} CATS_FOV;
#define POS_TOLERANCE_DEG (0.067) // 4 arcmin

class CatsMount : public INDI::Telescope, public INDI::GuiderInterface
{
    public:

        CatsMount();
        virtual ~CatsMount();

        virtual bool ISNewNumber(const char *dev, const char *name, double values[], char *names[], int n) override;
        virtual bool ISNewSwitch(const char *dev, const char *name, ISState *states, char *names[], int n) override;

    protected:
        virtual const char *getDefaultName() override;

        virtual bool Handshake() override;

        virtual bool initProperties() override;
        virtual bool updateProperties() override;

        virtual bool ReadScopeStatus() override;
        virtual bool saveConfigItems(FILE *fp) override;
        virtual bool updateTime(ln_date *utc, double utc_offset) override;
        virtual bool updateLocation(double latitude, double longitude, double elevation) override;
        virtual void TimerHit() override;

        virtual void debugTriggered(bool enable) override;
        virtual void simulationTriggered(bool enable) override;
        virtual bool Sync(double ra, double de) override;

        virtual bool Goto(double ra, double de) override;
        virtual bool Abort() override;
        virtual bool MoveNS(INDI_DIR_NS dir, TelescopeMotionCommand command) override;
        virtual bool MoveWE(INDI_DIR_WE dir, TelescopeMotionCommand command) override;

        // Slew Rate
        virtual bool SetSlewRate(int index) override;

/*

        virtual bool Park() override;
        virtual bool UnPark() override;



        // Parking
        virtual bool SetCurrentPark() override;
        virtual bool SetDefaultPark() override;

        // Track Mode
        virtual bool SetTrackMode(uint8_t mode) override;

        // Track Rate
        virtual bool SetTrackRate(double raRate, double deRate) override;

        // Track On/Off
        virtual bool SetTrackEnabled(bool enabled) override;

*/

        //Guide
        virtual IPState GuideNorth(uint32_t ms) override;
        virtual IPState GuideSouth(uint32_t ms) override;
        virtual IPState GuideEast(uint32_t ms) override;
        virtual IPState GuideWest(uint32_t ms) override;

    private:

        CatsMountCtrl *m_pCatsMountCtrl;

        /**
            * @brief getStartupData Get initial mount info on startup.
            */
        void getStartupData();

         /* Firmware */
         IText FirmwareT[1] {};
         ITextVectorProperty FirmwareTP;

        /* Raw EncoderPos */
        INumber RawEncoderPosN[2];
        INumberVectorProperty RawEncoderPosNP;

        // /* GetRawEncoderPos */
        ISwitch RawEncoderPosUpdateS[1];
        ISwitchVectorProperty RawEncoderPosUpdateSP;


        /* EncoderStep */
        INumber EncoderStepN[2];
        INumberVectorProperty EncoderStepNP;

        // /* EncoderStepInv */
        ISwitch EncoderStepRaInvS[2];
        ISwitchVectorProperty EncoderStepRaInvSP;
        ISwitch EncoderStepDecInvS[2];
        ISwitchVectorProperty EncoderStepDecInvSP;

        // init position
        ISwitch InitPositionS[1];
        ISwitchVectorProperty InitPositionSP;

        /* Hemisphere */
        ISwitch HemisphereS[2];
        ISwitchVectorProperty HemisphereSP;

        /* FoV */
        INumber FovN[3];
        INumberVectorProperty FovNP;
        
        /* Guide Rate */
        INumber GuideRateN[2];
        INumberVectorProperty GuideRateNP;

        // Reset Mount
        ISwitch ResetMountS[1];
        ISwitchVectorProperty ResetMountSP;

        // /* GPS Status */
        // ISwitch GPSStatusS[3];
        // ISwitchVectorProperty GPSStatusSP;

        // /* Time Source */
        // ISwitch TimeSourceS[3];
        // ISwitchVectorProperty TimeSourceSP;


        // /* Home Control */
        // ISwitch HomeS[3];
        // ISwitchVectorProperty HomeSP;


        // /* Slew Mode */
        // ISwitch SlewModeS[2];
        // ISwitchVectorProperty SlewModeSP;

        // /* Counterweight Status */
        // ISwitch CWStateS[2];
        // ISwitchVectorProperty CWStateSP;

        // TODO
// #if 0
//         /* PE Recording */
//         ISwitch PERecordS[2];
//         ISwitchVectorProperty PERecordSP;

//         /* PEC Playback */
//         ISwitch PEPlaybackS[2];
//         ISwitchVectorProperty PEPlaybackSP;
// #endif

        // /* Daylight Saving */
        // ISwitch DaylightS[2];
        // ISwitchVectorProperty DaylightSP;

        uint32_t DBG_SCOPE;

        CATS_HEMISPHERE currentHemi;
        bool mIsConnectedToTelescope;
        double mTargetRa;
        double mTargetDec;
 };

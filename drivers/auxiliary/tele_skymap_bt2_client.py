# -*- coding: utf-8 -*-
import sys
import time
import PyIndi
from enum import Enum
from pybleno import *
import signal
import tele_skymap_bt2_ble
 

indiclient = None
coordinateInterface = None
gotoInterface = None

initCoorindate = None
setTime = None
setGeoLoc = None

def showMessage(msg):
    try:
        globals()['teleSkymapObject'].showPyMessage(msg)
    except KeyError:
        print(msg)
    except UnicodeEncodeError:
        globals()['teleSkymapObject'].showPyMessage("Can not show a message because of UnicodeEncodeError")        
class GotoStatus(Enum):
    GOTO_IDLE = 0
    GOTO_BUSY = 1
    GOTO_COMPLETE = 2
    GOTO_ERROR = 3
    
 #communicate with Indi
class IndiClient(PyIndi.BaseClient):
    isConnected = False
    __telescope = None
    __isSyncSupported = False
    __isGotoSupported = False
    __isAbortSupported = False

    __gotoStatus = GotoStatus.GOTO_IDLE

    def __init__(self):
        super(IndiClient, self).__init__()
    def newDevice(self, d):
        if d.getDeviceName()== getDevName():
            pass
        pass
    def newProperty(self, p):
        if p.getDeviceName() == getDevName():
            #showMessage(p.getName())

            self.__telescope = p.getBaseDevice()
            if p.getName() == "CONNECTION":
                showMessage(p.getName() + ":" + getDevName())
                self.connectDevice(getDevName())
            elif p.getName()=="POLLING_PERIOD": 
                nvp=p.getNumber()
                print("poling " + str(nvp[0].value) )
            elif p.getName() == "DEVICE_PORT":
                print("port " + p.getText()[0].text)

            elif p.getName()=="EQUATORIAL_EOD_COORD": 
                nvp=p.getNumber()
                print("number " + str(nvp[0].value) + ":" + str(nvp[1].value))
            elif p.getName()=="TIME_UTC": 
                showMessage("settime")

                # if setTime != None:
                #     setTime.setOnTimeUpdatedCallback(self.onTimeUpdated)

                if not runFromDriver():
                    tx = p.getText()
                    tx[0].text = "2020-10-04T07:56:07"
                    tx[1].text = "9"
                    self.sendNewText(tx)

            elif p.getName()=="GEOGRAPHIC_COORD": 
                if not runFromDriver():# if this scipt run directly.
                    nvp=p.getNumber()
                    nvp[0].value = 35
                    nvp[1].value = 139
                    nvp[2].value = 30
                    self.sendNewNumber(nvp)
            elif p.getName()=="ENC_STEP": 
                nvp=p.getNumber()
                showMessage('EncStep = ' + str(nvp[0].value) + " / " + str(nvp[1].value))
                if not runFromDriver():
                    nvp[0].value = 8000
                    nvp[1].value = 9000
                    self.sendNewNumber(nvp)
            elif p.getName()=="ENC_STEP_RA_INV": 
                svp = p.getSwitch()
                showMessage('ENC_STEP_RA_INV = ' + str(svp[0].s) + " / " + str(svp[1].s))
                if not runFromDriver():
                    svp[0].s=PyIndi.ISS_ON
                    svp[1].s=PyIndi.ISS_OFF
                    self.sendNewSwitch(svp)
            elif p.getName()=="ENC_STEP_DEC_INV": 
                svp = p.getSwitch()
                showMessage('ENC_STEP_DEC_INV = ' + str(svp[0].s) + " / " + str(svp[1].s))
                if not runFromDriver():
                    svp[0].s=PyIndi.ISS_ON
                    svp[1].s=PyIndi.ISS_OFF
                    self.sendNewSwitch(svp)
            elif p.getName()=="INIT_POS": 
                pass
            elif p.getName() == "ON_COORD_SET":
                svp = p.getSwitch()
                if svp.nsp == 1 or svp.nsp == 3:
                    self.__isSyncSupported = True
                    showMessage('Sync Supported')
                if svp.nsp == 2 or svp.nsp == 3:
                    self.__isGotoSupported = True
                    showMessage('Goto Supported')

            elif p.getName() == "TELESCOPE_ABORT_MOTION":
                self.__isAbortSupported = True
                showMessage('Abort Supported')

        pass
    def removeProperty(self, p):
        pass
    def newBLOB(self, bp):
        pass
    def newSwitch(self, svp):
        if svp.name == "GOTO_STATE":
            if svp[0].s == 1:#GOTO_IDLE
                self.__gotoStatus = GotoStatus.GOTO_IDLE
            elif svp[1].s == 1:#GOTO_BUSY
                self.__gotoStatus = GotoStatus.GOTO_BUSY
            elif svp[2].s == 1:#GOTO_COMPLETE
                self.__gotoStatus = GotoStatus.GOTO_COMPLETE
                gotoInterface.setGoToStatus(tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.COMPLETED)
            elif svp[3].s == 1:#GOTO_ERROR
                self.__gotoStatus = GotoStatus.GOTO_ERROR
                gotoInterface.setGoToStatus(tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.SLEW_ERROR)
        pass
    def newNumber(self, nvp):
        if nvp.name == "EQUATORIAL_EOD_COORD": 
            # with open('aaaa.txt', mode='a') as f:
            #     f.write('RaDec =  ' + str(nvp[0].value) + "/" + str(nvp[1].value))
            #     f.write('\n')
            if initCoorindate != None and initCoorindate.isInitRequested():
#                globals()['teleSkymapObject'].initRequest()
                init_pos=self.__telescope.getSwitch('INIT_POS')
                if init_pos != None:
                    init_pos[0].s=PyIndi.ISS_ON
                    self.sendNewSwitch(init_pos)

            elif coordinateInterface != None:
                showMessage('RaDec = ' + str(nvp[0].value) + " / " + str(nvp[1].value) + " / state = " + str(nvp[0].nvp.s))
                if self.__gotoStatus == GotoStatus.GOTO_BUSY:
                    coordinateInterface.setRaDec([nvp[0].value, nvp[1].value], PyIndi.IPS_BUSY)
                elif self.__gotoStatus == GotoStatus.GOTO_ERROR:
                    coordinateInterface.setRaDec([nvp[0].value, nvp[1].value], PyIndi.IPS_ALERT)
                    self.__gotoStatus == GotoStatus.GOTO_IDLE
                else:
                    if self.__gotoStatus == GotoStatus.GOTO_COMPLETE:
                        self.__gotoStatus == GotoStatus.GOTO_IDLE
                    coordinateInterface.setRaDec([nvp[0].value, nvp[1].value], nvp[0].nvp.s)
                    
                if nvp[0].nvp.s == 0:#IPS_IDLE,
                    pass
                elif nvp[0].nvp.s == 1:#IPS_OK,
                    if  gotoInterface.getGoToStatus() == tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.SLEWING:
                        gotoInterface.setGoToStatus(tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.COMPLETED)

                    elif gotoInterface.getGoToStatus() == tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.CANCELING:
                        gotoInterface.setGoToStatus(tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.CANCELLED)
                elif nvp[0].nvp.s == 2:#IPS_BUSY,
                    pass
                else:#IPS_ALERT
                    if  gotoInterface.getGoToStatus() == tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.SLEWING:
                        gotoInterface.setGoToStatus(tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.SLEW_ERROR)
                    else:
                        gotoInterface.setGoToStatus(tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.CANCEL_ERROR)

                print('RaDec =  ' + str(nvp[0].value) + "/" + str(nvp[1].value))
        elif nvp.name == "FIELD_OF_VIEW":
            showMessage('FoV =' + str(nvp[0].value) + '/' + str(nvp[1].value) + '/' + str(nvp[2].value))
            coordinateInterface.setFoV([nvp[0].value, nvp[1].value, nvp[2].value])

        pass
    def newText(self, tvp):
        pass
    def newLight(self, lvp):
        pass
    def newMessage(self, d, m):
        showMessage('New message from telescope:' + d.messageQueue(m))
        pass
    def serverConnected(self):
        self.isConnected = True
        pass
    def serverDisconnected(self, code):
        self.isConnected = False
        pass
    def onGeoLocUpdated(self, geoloc):
        if(self.__telescope == None):
            showMessage('Telescope not connected')
        else:
            loc = geoloc.decode().split('/')
            pos = self.__telescope.getNumber('GEOGRAPHIC_COORD')
            pos[0].value = float(loc[0])
            pos[1].value = float(loc[1])
            pos[2].value = 0.0
            self.sendNewNumber(pos)

    def onTimeUpdated(self, tm):
        if(self.__telescope == None):
            showMessage('Telescope not connected')
        else:
            showMessage(tm.decode())
            tma = tm.decode().split('/')
            timeUTC = self.__telescope.getText('TIME_UTC')
            timeUTC[0].text = tma[0]
            timeUTC[1].text = tma[1]
            showMessage(timeUTC[0].text)
            showMessage(timeUTC[1].text)
            self.sendNewText(timeUTC)
    def onGoToOrdered(self, ra, dec):
        global gotoInterface
        if(self.__telescope == None):
            showMessage('Telescope not connected')
            gotoInterface.setGoToStatus(tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.SLEW_ERROR)
        elif not self.__isGotoSupported:
            showMessage('Goto Not Suppoted')
            gotoInterface.setGoToStatus(tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.SLEW_ERROR)            
        else:
            showMessage("GoTo Ordered  RA: " + str(ra) + " DEC:" + str(dec))
            onset = self.__telescope.getSwitch('ON_COORD_SET')
            onset[0].s=PyIndi.ISS_OFF   #Track
            onset[1].s=PyIndi.ISS_ON    #Slew
            onset[2].s=PyIndi.ISS_OFF   #Sync
            self.sendNewSwitch(onset)

            radec = self.__telescope.getNumber('EQUATORIAL_EOD_COORD')
            radec[0].value = float(ra)
            radec[1].value = float(dec)
            self.sendNewNumber(radec)
            gotoInterface.setGoToStatus(tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.SLEWING)

    def onAbortOrdered(self):
        global gotoInterface
        if(self.__telescope == None):
            showMessage('Telescope not connected')
            gotoInterface.setGoToStatus(tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.CANCEL_ERROR)
        elif not self.__isAbortSupported:
            showMessage('Abort Not Suppoted')
            gotoInterface.setGoToStatus(tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.CANCEL_ERROR)
        else:
            showMessage("Abort Ordered")
            abortSW = self.__telescope.getSwitch("TELESCOPE_ABORT_MOTION")
            abortSW[0].s = PyIndi.ISS_ON
            self.sendNewSwitch(abortSW)
            gotoInterface.setGoToStatus(tele_skymap_bt2_ble.GoToCharacteristic.GoToStatus.CANCELING)
            
def runFromDriver():
    try:
        globals()['teleSkymapObject'].getRunningStatus()
        return True
    except KeyError:
        return False

def getRunningStatus():
    try:
        return globals()['teleSkymapObject'].getRunningStatus()
    except KeyError:
        return True

def getDevName():
    try:
        return globals()['activeDevice']
    except KeyError:
        return 'CatsNJPxxx'


#Communicate with BLE

class BlenoCtrl:

    bleno = None
    errorCount = 0
    isAdvertisingRunning = False

    def __init__(self):
        self.bleno = Bleno()
        self.errorCount = 0
        self.isAdvertisingRunning = False

    def __del__(self):
        del self.bleno

    def onStateChange(self, state):
        msg ='on -> stateChange: ' + state
        showMessage(msg)

        if (state == 'poweredOn'):
            self.bleno.startAdvertising(getDevName()[:28], ['ed00']) #advertising data max 31bytes including length + adtype
            self.isAdvertisingRunning = True
        else:
            self.bleno.stopAdvertising()
            self.isAdvertisingRunning = False

    def onAdvertisingStart(self, error):
        msg = 'on -> advertisingStart: ' + ('error ' + str(error) if error else 'success')
        showMessage(msg)

        global indiclient
        if not error:
            self.errorCount = 0
            global coordinateInterface
            global initCoorindate
            global setTime
            global setGeoLoc
            global gotoInterface
            
            coordinateInterface = tele_skymap_bt2_ble.RaDecCharacteristic('ed0F')
            initCoorindate = tele_skymap_bt2_ble.InitCharacteristic('ed0e')
            setTime = tele_skymap_bt2_ble.ReceiveStringCharacteristic('ed0c')
            setTime.setOnStringReceivedCallback(indiclient.onTimeUpdated)

            setGeoLoc = tele_skymap_bt2_ble.ReceiveStringCharacteristic('ed0d')
            setGeoLoc.setOnStringReceivedCallback(indiclient.onGeoLocUpdated)

            gotoInterface = tele_skymap_bt2_ble.GoToCharacteristic('ed0b')
            gotoInterface.setOnGoToReceivedCallback(indiclient.onGoToOrdered)
            gotoInterface.setOnCancelReceivedCallback(indiclient.onAbortOrdered)


#            showMessage("Not Error")
            self.bleno.setServices([
                BlenoPrimaryService({
                    'uuid': 'ed00',
                    'characteristics': [ 
                        coordinateInterface,
                        initCoorindate,
                        setTime,
                        setGeoLoc,
                        gotoInterface
                    ]
                })
            ])
        else:
            if self.isAdvertisingRunning == True:
                self.bleno.stopAdvertising()
                self.isAdvertisingRunning = False
            self.bleno.startAdvertising('AdvertisingError', ['ed00'])

    def onAdvertisingStop(self):
        showMessage('Advertising stopped')

    def startBleno(self):
        self.errorCount = 0
        self.bleno.on('stateChange', self.onStateChange)
        self.bleno.on('advertisingStart', self.onAdvertisingStart)
        self.bleno.start()
        showMessage('bleno started')

    def stopBleno(self):
        self.bleno.stopAdvertising()
        self.bleno.disconnect()
        showMessage('bleno disconnected')

def shutdownClient():
    global indiclient
    if indiclient is not None:
        try:
            if indiclient.isConnected:
                indiclient.disconnectServer()
                while indiclient.isConnected:
                    time.sleep(1)
                
            # SWIGのC++オブジェクト参照を強制的に解放
#            indiclient.__disown__() 
#            del indiclient
#            indiclient = None
        except Exception as e:
            print(f"Shutdown error: {e}")


def main():
    global indiclient
    indiclient=IndiClient()
 #   blenoCtrl = BlenoCtrl()
 #   blenoCtrl.startBleno()
 
    indiclient.setServer("localhost",7624)

    indiclient.watchDevice(getDevName())
    if getRunningStatus():
        try:
            indiclient.connectServer()
            while not indiclient.isConnected:
                time.sleep(1)

            while True:
                time.sleep(1)
                if not getRunningStatus():
                    break

        except OSError:
            showMessage('oeerror ' + str(getRunningStatus()))

#    shutdownClient()

#    blenoCtrl.stopBleno()
#    del blenoCtrl
    showMessage('Python end running')

if __name__ == '__main__':
	main()

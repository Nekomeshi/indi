# -*- coding: utf-8 -*-
import sys
import time
from enum import Enum
from pybleno import *
from tele_skymap_bt2_ble import *

import asyncio
import indipyclient as ipc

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

class IndiClient(ipc.IPyClient):
    __telescope = None
    __isSyncSupported = False
    __isGotoSupported = False
    __isAbortSupported = False
    __gotoStatus = GotoStatus.GOTO_IDLE
    
    async def rxevent(self, event):
        if event.devicename == None:
            if isinstance(event, ipc.Message):
                self.__newMessage(event)
                return
            elif isinstance(event, ipc.ConnectionMade):
                self.__serverConnected(event)
                return
            elif isinstance(event, ipc.ConnectionLost):
                self.__serverDisconnected(event)
                return

        if event.devicename != getDevName():
            return

        if self.__telescope == None:
            self.__telescope = event.device
            print("new Device = " +  self.__telescope.devicename + "/ " + str(self.connected))

        if self.__telescope == None: #in case that event.device is None
            return


#        showMessage(str(event.devicename) + "/" + str(event.vectorname) + "/" + str(event.eventtype))

        if event.eventtype == "Define":
            await self.__newProperty(event)
            return
        elif event.eventtype == "Set":
            if isinstance(event, ipc.setNumberVector):
                await self.__newNumber(event)
                return
            if isinstance(event, ipc.setSwitchVector):
                await self.__newSwitch(event)
                return
            if isinstance(event, ipc.setLightVector):
                self.__newLight(event)
                return
        elif isinstance(event, ipc.Message):
                self.__newMessage(event)
                return
                
    async def __newProperty(self, event):
        print("New Property " + str(event.vectorname))
        if event.vectorname == "CONNECTION":
            vector = self[event.devicename]["CONNECTION"]
            # 既に接続済みなら何もしない
            if vector["CONNECT"] == "On":
                showMessage(event.devicename + " is already connected")
                return

            print("send CONNECT=On")

            await vector.send_newSwitchVector(
                members={
                    "CONNECT": "On",
                    "DISCONNECT": "Off"
                })
            showMessage("Connecting to " + event.devicename)

            return
        elif event.vectorname =="TIME_UTC":
            showMessage("settime")
            vector = self[event.devicename]["TIME_UTC"]
            # if setTime != None:
            #     setTime.setOnTimeUpdatedCallback(self.onTimeUpdated)

            if not runFromDriver():
                await vector.send_newTextVector(
                    members={
                        "UTC": "2020-10-04T07:56:07",
                        "OFFSET": "9"
                    })
            return
        elif event.vectorname == "GEOGRAPHIC_COORD":
            print("coord")
            vector = self[event.devicename]["GEOGRAPHIC_COORD"]
            if not runFromDriver():  # if this scipt run directly.
                await vector.send_newNumberVector(
                    members={
                        "LAT": 35,
                        "LONG": 139,
                        "ELEV": 30
                   })
            return
        elif event.vectorname == "ENC_STEP":
            vector = self[event.devicename]["ENC_STEP"]
            if not runFromDriver():
                await vector.send_newNumberVector(
                    members={"RA_ENC_STEP": 8000,
                            "DEC_ENC_STEP":9000

                   })
            return
        elif event.vectorname == "ENC_STEP_RA_INV":
            vector = self[event.devicename]["ENC_STEP_RA_INV"]
            if not runFromDriver():
                await vector.send_newSwitchVector(
                    members={
                    	"CONNECT": "On",
                    	"DISCONNECT": "Off"
                  })
            return
        elif event.vectorname == "ENC_STEP_DEC_INV":
            vector = self[event.devicename]["ENC_STEP_DEC_INV"]
            if not runFromDriver():
                await vector.send_newSwitchVector(
                    members={
                     	"CONNECT": "On",
                        "DISCONNECT": "Off"
                })
            return
        elif event.vectorname == "ON_COORD_SET":
            vector = self[event.devicename]["ON_COORD_SET"]
            sz = len(vector)
            if sz == 1 or sz == 3:
                self.__isSyncSupported = True
                showMessage('Sync Supported')
            if sz == 2 or sz == 3:
                self.__isGotoSupported = True
                showMessage('Goto Supported')
            return
        elif event.vectorname == "TELESCOPE_ABORT_MOTION":
            self.__isAbortSupported = True
            showMessage('Abort Supported')
            return
        elif event.vectorname == "GOTO_STATE": #使われていないっぽい
            print(str(self[event.devicename]["GOTO_STATE"]))
            return
    async def __newNumber(self, event):
        print("New Number " + str(event.vectorname))
        if event.vectorname == "EQUATORIAL_EOD_COORD":
            # with open('aaaa.txt', mode='a') as f:
            #     f.write('RaDec =  ' + str(nvp[0].value) + "/" + str(nvp[1].value))
            #     f.write('\n')
            if initCoorindate != None and initCoorindate.isInitRequested():
##              globals()['teleSkymapObject'].initRequest()
                vector = self[event.devicename]["INIT_POS"]
                if vector != None:
                    await vector.send_newSwitchVector(
                        members={
                             "Init": "On"
                    })

            elif coordinateInterface != None:
                vector = self[event.devicename]["EQUATORIAL_EOD_COORD"]
                showMessage('RaDec = ' + str(vector["RA"]) + " / " + str(vector["DEC"]) + " state = " + vector.state)
                ips = IPState.IDLE
                if vector.state == "Idle":
                    ips = IPState.IDLE
                elif vector.state == "Ok":
                    ips = IPState.OK
                elif vector.state == "Busy":
                    ips = IPState.BUSY
                else:
                    ips = IPState.ALERT
                    
                if self.__gotoStatus == GotoStatus.GOTO_BUSY:
                    coordinateInterface.setRaDec([float(vector["RA"]), float(vector["DEC"])], IPState.BUSY)
                elif self.__gotoStatus == GotoStatus.GOTO_ERROR:
                    coordinateInterface.setRaDec([float(vector["RA"]), float(vector["DEC"])], IPState.ALERT)
                    self.__gotoStatus == GotoStatus.GOTO_IDLE
                else:
                    if self.__gotoStatus == GotoStatus.GOTO_COMPLETE:
                        self.__gotoStatus == GotoStatus.GOTO_IDLE
                    coordinateInterface.setRaDec([float(vector["RA"]), float(vector["DEC"])], ips)
                    
                if ips == IPState.IDLE:
                    pass
                elif ips == IPState.OK:
                    if  gotoInterface.getGoToStatus() == GoToCharacteristic.GoToStatus.SLEWING:
                        gotoInterface.setGoToStatus(GoToCharacteristic.GoToStatus.COMPLETED)

                    elif gotoInterface.getGoToStatus() == GoToCharacteristic.GoToStatus.CANCELING:
                        gotoInterface.setGoToStatus(GoToCharacteristic.GoToStatus.CANCELLED)
                elif ips == IPState.BUSY:#IPS_BUSY,
                    pass
                else:#IPS_ALERT
                    if  gotoInterface.getGoToStatus() == GoToCharacteristic.GoToStatus.SLEWING:
                        gotoInterface.setGoToStatus(GoToCharacteristic.GoToStatus.SLEW_ERROR)
                    else:
                        gotoInterface.setGoToStatus(GoToCharacteristic.GoToStatus.CANCEL_ERROR)
        elif event.vectorname == "FIELD_OF_VIEW":
            vector = self[event.devicename]["FIELD_OF_VIEW"]
            showMessage('FoV =' + str(vector['FOV_WIDTH']) + '/' + str(vector['FOV_HEIGHT]']) + '/' + str(vector['FOV_ROT']))
            coordinateInterface.setFoV(float(vector['FOV_WIDTH']), float(vector['FOV_HEIGHT']),float(vector['FOV_ROT']))                        
        pass

    async def __newSwitch(self, event):
        print("New Switch " + str(event.vectorname))
        if event.vectorname == "GOTO_STATE": #使われていないっぽい どうやってGoToの状態を返しているんだ？
            vector = self[event.devicename]["GOTO_STATE"]
            print(str(vector))
            if vector["GOTO_IDLE"] == "On":
                self.__gotoStatus = GotoStatus.GOTO_IDLE
            elif vector["GOTO_BUSY"] == "On":
                self.__gotoStatus = GotoStatus.GOTO_BUSY
            elif vector["GOTO_COMPLETE"] == "On":
                self.__gotoStatus = GotoStatus.GOTO_COMPLETE
                gotoInterface.setGoToStatus(GoToCharacteristic.GoToStatus.COMPLETED)
            elif vector["GOTO_ERROR"] == "On":
                self.__gotoStatus = GotoStatus.GOTO_ERROR
                gotoInterface.setGoToStatus(GoToCharacteristic.GoToStatus.SLEW_ERROR)
        pass
    def __newMessage(self, event):
        print("New Message " + str(event.message))
        pass
    def __newLight(self, event):
        pass
    def __serverConnected(self, event):
        print("Server Connected ")
        pass
    def __serverDisconnected(self, event):
        print("Server Disconnected")
        pass


    async def onGeoLocUpdated(self, geoloc):
        if(self.__telescope == None):
            showMessage('Telescope not connected')
        else:
            loc = geoloc.decode().split('/')
            vector = self[self.__telescope.devicename]['GEOGRAPHIC_COORD']
            await vector.send_newNumberVector(members = {"LAT":float(loc[0]), "LONG": float(loc[1]), "ELEV": 0})
    async def onTimeUpdated(self, tm):
        if(self.__telescope == None):
            showMessage('Telescope not connected')
        else:
            showMessage(tm.decode())
            tma = tm.decode().split('/')
            vector = self[self.__telescope.devicename]['TIME_UTC']
            await vector.send_newTextVector(members={'UTC':tma[0], 'OFFSET':tma[1]})
    async def onGoToOrdered(self, ra, dec):
        global gotoInterface
        if(self.__telescope == None):
            showMessage('Telescope not connected')
            gotoInterface.setGoToStatus(GoToCharacteristic.GoToStatus.SLEW_ERROR)
        elif not self.__isGotoSupported:
            showMessage('Goto Not Suppoted')
            gotoInterface.setGoToStatus(GoToCharacteristic.GoToStatus.SLEW_ERROR)
        else:
            showMessage("GoTo Ordered  RA: " + str(ra) + " DEC:" + str(dec))
            vector = self[self.__telescope.devicename]['ON_COORD_SET']
            await vector.send_newSwitchVector(members={'TRACK':'Off', 'SLEW':'On', 'SYNC':'Off'})

            vector = self[self.__telescope.devicename]['EQUATORIAL_EOD_COORD']
            await vector.send_newNumberVector(members={'RA': float(ra), 'DEC':float(dec)})
            gotoInterface.setGoToStatus(GoToCharacteristic.GoToStatus.SLEWING)

    async def onAbortOrdered(self):
        global gotoInterface
        if(self.__telescope == None):
            showMessage('Telescope not connected')
            gotoInterface.setGoToStatus(GoToCharacteristic.GoToStatus.CANCEL_ERROR)
        elif not self.__isAbortSupported:
            showMessage('Abort Not Suppoted')
            gotoInterface.setGoToStatus(GoToCharacteristic.GoToStatus.CANCEL_ERROR)
        else:
            showMessage("Abort Ordered")
            vector = self[self.__telescope.devicename]["TELESCOPE_ABORT_MOTION"]
            await vector.send_newSwitchVector(members={'ABORT':'On'})
            gotoInterface.setGoToStatus(GoToCharacteristic.GoToStatus.CANCELING)

    async def hardware(self):
        while getRunningStatus():
            await asyncio.sleep(1)
        self.shutdown()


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
            
            coordinateInterface = RaDecCharacteristic('ed0F')
            initCoorindate = InitCharacteristic('ed0e')
            setTime = ReceiveStringCharacteristic('ed0c')
            setTime.setOnStringReceivedCallback(indiclient.onTimeUpdated, True)

            setGeoLoc = ReceiveStringCharacteristic('ed0d')
            setGeoLoc.setOnStringReceivedCallback(indiclient.onGeoLocUpdated, True)

            gotoInterface = GoToCharacteristic('ed0b')
            gotoInterface.setOnGoToReceivedCallback(indiclient.onGoToOrdered, True)
            gotoInterface.setOnCancelReceivedCallback(indiclient.onAbortOrdered, True)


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

def main():
    global indiclient

    indiclient = IndiClient()

    blenoCtrl = BlenoCtrl()
    blenoCtrl.startBleno()

    asyncio.run(indiclient.asyncrun())

    blenoCtrl.stopBleno()
    del blenoCtrl
    showMessage('Python end running')

if __name__ == '__main__':
	main()

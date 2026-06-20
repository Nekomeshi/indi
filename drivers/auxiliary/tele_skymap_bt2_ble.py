from pybleno import Characteristic
from enum import IntEnum
import array
import struct
import sys
import traceback
import threading
import asyncio

class IPState(IntEnum):
    IDLE = 0
    OK = 1
    BUSY = 2
    ALERT = 3

class RaDecCharacteristic(Characteristic):


    _isSynced = False
    _radec = [0.0,0.0]
    _lock = threading.Lock()
    _fov = [-1.0, -1.0, 0.0]
    _state = IPState.IDLE
    
    def isSynced(self):
        self._lock.acquire()
        isSynced = self._isSynced
        self._lock.release()
        return isSynced

    def getRaDec(self):
        self._lock.acquire()
        self._isSynced = False
        radec = self._radec
        self._lock.release()
        return radec

    def setRaDec(self, radec, state):
        self._lock.acquire()
        if not self._isSynced:
            self._radec = radec
            self._state = state
        self._lock.release()

    def setFoV(self, fov):
        self._lock.acquire()
        self._fov = fov
        self._lock.release()


    def __init__(self, uuid):
        Characteristic.__init__(self, {
            'uuid': uuid,
            'properties': ['read', 'write'],
#            'properties': ['read', 'write', 'notify'],
            'value': None
          })
        
        self._value = array.array('B', [0] * 0)
        self._updateValueCallback = None
          
    def onReadRequest(self, offset, callback):
        # print('RaDecCharacteristic - %s - onReadRequest: value = %s' % (self['uuid'], [hex(c) for c in self._value]))
        #WriteCharacteristic can send upto 21 bytes.
        listRaDec = list(struct.pack('>fffffb', *(self._radec + self._fov + [self._state])))
#        print(str(struct.unpack('>dd', struct.pack('>dd', *self._radec))))
        self._value = array.array('B', listRaDec)
        callback(Characteristic.RESULT_SUCCESS, self._value)
    
    def onWriteRequest(self, data, offset, withoutResponse, callback):
        radec = struct.unpack('>dd', struct.pack('B'*len(data), *data))
        if radec[0] != self._radec[0] or radec[1] != self._radec[1]:
            self._lock.acquire()
            self._isSynced = True
            self._radec = list(radec)
            self._lock.release()
    
#        with open('aaaa.txt', mode='a') as f:
#            f.write('xxxxxxxx ')
#            f.write(str(self._radec))
#            f.write('\n')

        callback(Characteristic.RESULT_SUCCESS)
        
    def onSubscribe(self, maxValueSize, updateValueCallback):
        print('EchoCharacteristic - onSubscribe')
        
        self._updateValueCallback = updateValueCallback

    def onUnsubscribe(self):
        print('EchoCharacteristic - onUnsubscribe')
        
        self._updateValueCallback = None


class InitCharacteristic(Characteristic):
    _isInitRequested = False
    _lock = threading.Lock()

    def isInitRequested(self):
        self._lock.acquire()
        isInitRequested = self._isInitRequested
        self._isInitRequested = False
        self._lock.release()
        return isInitRequested

    def __init__(self, uuid):
        Characteristic.__init__(self, {
            'uuid': uuid,
            'properties': ['write'],
            'value': None
          })
        
        self._value = array.array('B', [0] * 0)
        self._updateValueCallback = None
          
    def onWriteRequest(self, data, offset, withoutResponse, callback):
        # print('initCharacteristic - %s - onWriteRequest: value = %s' % (self['uuid'], [hex(c) for c in self._value]))
        self._lock.acquire()
        self._isInitRequested = True
        self._lock.release()

        callback(Characteristic.RESULT_SUCCESS)
        
    def onSubscribe(self, maxValueSize, updateValueCallback):
        print('EchoCharacteristic - onSubscribe')
        
        self._updateValueCallback = updateValueCallback

    def onUnsubscribe(self):
        print('EchoCharacteristic - onUnsubscribe')
        
        self._updateValueCallback = None

class ReceiveStringCharacteristic(Characteristic):
    _lock = threading.Lock()
    _onStringReceived = None
    _isAwaitNeeded = False

    def __init__(self, uuid):
        Characteristic.__init__(self, {
            'uuid': uuid,
            'properties': ['write'],
            'value': None
          })
        
        self._value = array.array('B', [0] * 0)
        self._updateValueCallback = None
          
    def onWriteRequest(self, data, offset, withoutResponse, callback):
        print('TimeCharacteristic - %s - onWriteRequest: value = %s' % (self['uuid'], data))
        self._lock.acquire()
        if self._onStringReceived != None:
            if self._isAwaitNeeded:
                asyncio.run(self._onStringReceived(data))
            else:
                self._onStringReceived(data)
        self._lock.release()

        callback(Characteristic.RESULT_SUCCESS)
        
    def onSubscribe(self, maxValueSize, updateValueCallback):
        print('EchoCharacteristic - onSubscribe')
        
        self._updateValueCallback = updateValueCallback

    def onUnsubscribe(self):
        print('EchoCharacteristic - onUnsubscribe')
        
        self._updateValueCallback = None

    def setOnStringReceivedCallback(self, callback, awaitNeeded):
        self._onStringReceived = callback
        self._isAwaitNeeded = awaitNeeded


class GoToCharacteristic(Characteristic):
    class GoToStatus(IntEnum):
        IDLE = 0
        SLEW_ORDERED = 1
        SLEWING = 2
        COMPLETED = 3
        SLEW_ERROR = 4
        CANCEL_ORDERED = 5
        CANCELING = 6
        CANCELLED = 7
        CANCEL_ERROR = 8


    _onGoToReceived = None
    _isAwaitNeeded_GoToReceived = False
    _onCancelReceived = None
    _isAwaitNeededCancelReceived = False


    _gotoStatus = GoToStatus.IDLE

    _lock = threading.Lock()

    def getGoToStatus(self):
        self._lock.acquire()
        status = self._gotoStatus
        self._lock.release()
        return status

    def setGoToStatus(self, status):
        self._lock.acquire()
        self._gotoStatus = status
        self._lock.release()

    def __init__(self, uuid):
        Characteristic.__init__(self, {
            'uuid': uuid,
            'properties': ['read', 'write'],
#            'properties': ['read', 'write', 'notify'],
            'value': None
          })
        
        self._value = array.array('B', [0] * 0)
        self._updateValueCallback = None
          
    def onReadRequest(self, offset, callback):
        # print('RaDecCharacteristic - %s - onReadRequest: value = %s' % (self['uuid'], [hex(c) for c in self._value]))
        #WriteCharacteristic can send upto 21 bytes.
        status = self.getGoToStatus()
        self._value = array.array('B', [status])
        if status == self.GoToStatus.COMPLETED or status == self.GoToStatus.SLEW_ERROR or \
            status == self.GoToStatus.CANCELLED or status == self.GoToStatus.CANCEL_ERROR:
            self.setGoToStatus(self.GoToStatus.IDLE)
        callback(Characteristic.RESULT_SUCCESS, self._value)
    
    def onWriteRequest(self, data, offset, withoutResponse, callback):
        d = data.decode()
        if d[0] == 'g':#goto
            radec = d[1:].split('/')
            self.setGoToStatus(self.GoToStatus.SLEW_ORDERED)
            if self._onGoToReceived != None:
                if self._isAwaitNeeded_GoToReceived:
                    asyncio.run(self._onGoToReceived(float(radec[0]), float(radec[1])))
                else:
                    self._onGoToReceived(float(radec[0]), float(radec[1]))
        elif d[0] == 'a':#abort
            self.setGoToStatus(self.GoToStatus.CANCEL_ORDERED)
            if self._onCancelReceived != None:
                if self._isAwaitNeededCancelReceived:
                    asyncio.run(self._onCancelReceived())
                else:
                    self._onCancelReceived()

        callback(Characteristic.RESULT_SUCCESS)
        
    def onSubscribe(self, maxValueSize, updateValueCallback):
        print('EchoCharacteristic - onSubscribe')
        
        self._updateValueCallback = updateValueCallback

    def onUnsubscribe(self):
        print('EchoCharacteristic - onUnsubscribe')
        
        self._updateValueCallback = None

    def setOnGoToReceivedCallback(self, callback, awaitNeeded):
        self._onGoToReceived  = callback
        self._isAwaitNeeded_GoToReceived = awaitNeeded
    
    def setOnCancelReceivedCallback(self, callback, awaitNeeded):
        self._onCancelReceived  = callback
        self._isAwaitNeededCancelReceived = awaitNeeded
        

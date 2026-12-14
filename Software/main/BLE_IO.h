//Head
#ifndef BLE_IO_H
#define BLE_IO_H
#include <NimBLEDevice.h>
#include "PCM.h"
#include "Constants.h"

//#define DEBUG_BLE_ON// Descomente para usar o debug serial do BLE

#ifdef DEBUG_BLE_ON
    #define debugF_BLE(...)     Serial.printf(__VA_ARGS__)
    #define debug_BLE(...)      Serial.print(__VA_ARGS__)
    #define debugLn_BLE(...)    Serial.println(__VA_ARGS__)
  #else
    #define debugF_BLE(...)
    #define debug_BLE(...)
    #define debugLn_BLE(...)
#endif

class BLE_IO{
  private:
    class ServerCallbacks : public NimBLEServerCallbacks {
      private:
      BLE_IO* parent;
      public:
      ServerCallbacks(BLE_IO* p) : parent(p) {}
      void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override;
      void onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) override;
      void onMTUChange(uint16_t MTU, NimBLEConnInfo& connInfo) override;
    } serverCallbacks;

    class CharacteristicCallbacks : public NimBLECharacteristicCallbacks {
      private:
        BLE_IO* parent;
      public:
        CharacteristicCallbacks(BLE_IO* p) : parent(p){}
        void onRead(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override;
        void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override;
        void onStatus(NimBLECharacteristic* pCharacteristic, int code) override;
        void onSubscribe(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo, uint16_t subValue) override;
    } chrCallbacks;

    class RxCallbacks : public NimBLECharacteristicCallbacks {
      private:
      BLE_IO* parent;
      public:
      RxCallbacks(BLE_IO* p) : parent(p) {}
      void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override;
    };

    void setSampleRate();

    static NimBLEServer* pServer;
    NimBLECharacteristic* pTxCharacteristic;
    NimBLECharacteristic* pRxCharacteristic;
    bool rxFlag = false;
    String rxValue;
    volatile int16_t status = -1;
  public:
    PCM_Mode mode = Calib;
    float A = 0.0f, Fi = 0.0f, Ff = 0.0f;
    bool liga = false;
    bool newConfig = true;
    BLE_IO() : serverCallbacks(this), chrCallbacks(this) {};
    void begin(const char* name);
    bool write(const char* msg);
    void loopBle();
    bool connection = false;
};

extern BLE_IO ble;
#endif
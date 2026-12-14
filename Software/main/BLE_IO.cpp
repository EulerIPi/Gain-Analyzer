//Body:
#include "BLE_IO.h"

NimBLEServer* BLE_IO::pServer = nullptr;

void BLE_IO::ServerCallbacks::onMTUChange(uint16_t MTU, NimBLEConnInfo& connInfo) {
  debugF_BLE("MTU updated: %u for connection ID: %u\n", MTU, connInfo.getConnHandle());
  debugF_BLE("MTU efetivo: %u\n", MTU);
}

void BLE_IO::CharacteristicCallbacks::onRead(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo)  {
  debugF_BLE("%s : onRead(), value: %s\n", pCharacteristic->getUUID().toString().c_str(), pCharacteristic->getValue().c_str());
}

void BLE_IO::CharacteristicCallbacks::onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo)  {
  debugF_BLE("%s : onWrite(), value: %s\n", pCharacteristic->getUUID().toString().c_str(), pCharacteristic->getValue().c_str());
}

void BLE_IO::CharacteristicCallbacks::onStatus(NimBLECharacteristic* pCharacteristic, int code)  {
  debugF_BLE("Notification/Indication return code: %d, %s\n", code, NimBLEUtils::returnCodeToString(code));
  parent->status = code;
}

void BLE_IO::CharacteristicCallbacks::onSubscribe(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo, uint16_t subValue)  {
  std::string str  = "Client ID: ";
  str += std::to_string(connInfo.getConnHandle());
  str += " Address: ";
  str += connInfo.getAddress().toString();
  switch(subValue){
    case 0:
      str += " Unsubscribed to ";
    break;
    case 1:
      str += " Subscribed to notifications for ";
    break;
    case 2:
      str += " Subscribed to indications for ";
    break;
    case 3:
      str += " Subscribed to notifications and indications for ";
  }
  str += std::string(pCharacteristic->getUUID());

  debugF_BLE("%s\n", str.c_str());
}

//Callbacks que interessam:

void BLE_IO::ServerCallbacks::onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) {
  debugF_BLE("Client connected:\n%s", connInfo.toString().c_str());
  pServer->updateConnParams(connInfo.getConnHandle(), 24, 48, 0, 180);
  parent->connection = true;
}

void BLE_IO::ServerCallbacks::onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) {
  debugF_BLE("Client disconnected - start advertising\n");
  NimBLEDevice::startAdvertising();
  parent->connection = false;
}

void BLE_IO::RxCallbacks::onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo)  {
  parent->rxValue = pCharacteristic->getValue();
  if (parent->rxValue.length() > 0) {
    debugF_BLE("Recebido: %s", parent->rxValue.c_str());
    parent->rxFlag = true;
  }
}

void BLE_IO::begin(const char* name) {
  debugLn_BLE("Starting BLE UART Server");

  NimBLEDevice::init(name);// Inicializa BLE
  NimBLEDevice::setSecurityAuth(false, false, false);// Desativa senha
  NimBLEDevice::setMTU(517);   // máximo prático (MTU real = 517 - 3 = 514 bytes de payload)
  pServer = NimBLEDevice::createServer();// Cria servidor
  
  NimBLEService* pUartService  =  pServer->createService("6E400001-B5A3-F393-E0A9-E50E24DCCA9E");// Cria serviço UART    
  pTxCharacteristic = pUartService->createCharacteristic("6E400003-B5A3-F393-E0A9-E50E24DCCA9E", NIMBLE_PROPERTY::NOTIFY);// TX → ESP envia dados
  pRxCharacteristic = pUartService->createCharacteristic("6E400002-B5A3-F393-E0A9-E50E24DCCA9E", NIMBLE_PROPERTY::WRITE);// RX → ESP recebe dados
  pRxCharacteristic->setCallbacks(new RxCallbacks(this));// Callback para dados recebidos

  pUartService->start();// Inicia serviço

  //Seta os callBacks
  pServer->setCallbacks(&serverCallbacks);
  pTxCharacteristic->setCallbacks(&chrCallbacks);

  //Advertising:
  NimBLEAdvertising* pAdvertising = NimBLEDevice::getAdvertising();
  pAdvertising->setName(name);
  pAdvertising->addServiceUUID(pUartService->getUUID());
  pAdvertising->start();
  debugLn_BLE("BLE UART Ready");
}

bool BLE_IO::write(const char* msg) {
  if (!pServer->getConnectedCount()) return false;
  static char bufferMsg[512];
  snprintf(bufferMsg, sizeof(bufferMsg), "%s\n", msg);
  pTxCharacteristic->setValue(bufferMsg);
  unsigned long timeout = millis() + 5000;
  do{
    status = -1;
    if (pTxCharacteristic->notify()) for(uint i = 0; i<10 && status == -1; i++) vTaskDelay(10);//Se conseguiu notificar, espera até ter retorno ou dar 100ms
    if(status == 0) return true;//Se deu certo retorna true
  }while(millis() < timeout);
  return false;    // desistiu após timeout
}

float convertToFloat(String str){
  for(uint8_t i = 0; i < str.length(); i++){
    char c = str[i];
    if(c >= '0' && c <= '9') return str.substring(i).toFloat();//Desconsidera negativos porque não existe frequência nem amplitude negativa
  }
  return 0.0f;
}

int convertToInt(String str){
  for(uint8_t i = 0; i < str.length(); i++){
    char c = str[i];
    if(c >= '0' && c <= '9' || c == '-') return str.substring(i).toInt();
  }
  return 0;
}


void BLE_IO::setSampleRate(){
  float sr = (Fi <= Ff)? Ff*2 : Fi*2;
  if(sr <= 8e3f){
    pcm.SAMPLE_RATE = kHz8;
  }else if(sr <= 16e3f){
    pcm.SAMPLE_RATE = kHz16;
  }else if(sr <= 32e3f){
    pcm.SAMPLE_RATE = kHz32;
  }else if(sr <= 44.1e3f){
    pcm.SAMPLE_RATE = kHz44_1;
  }else if(sr <= 48e3f){
    pcm.SAMPLE_RATE = kHz48;
  }else if(sr <= 88.2e3f){
    pcm.SAMPLE_RATE = kHz88_2;
  }else{
    pcm.SAMPLE_RATE = kHz96;
  }
  pcm.reset();
  char out[37];
  snprintf(out, sizeof(out), "\nQuantization: %0.2f, freq: 0-%0.2fHz\n", ((float)pcm.SAMPLE_RATE)/FFT_SIZE, ((float)pcm.SAMPLE_RATE)/2);
  write(out);
}

void BLE_IO::loopBle() {
  uint8_t error;
  if(rxFlag){//Se tiver novos dados
    error = 0;
    rxFlag = false;//Diz que ja tratou
    if (rxValue.length() > 1) {//Se a string não for vazia
      if(rxValue[0] == 'F' || rxValue[0] == 'f'){//Frequência
        if(rxValue[1] == 'I' || rxValue[1] == 'i'){
          Fi = convertToFloat(rxValue);
          char out[32];
          snprintf(out, sizeof(out), "\nFi:%0.2f\n", Fi);
          write(out);
          setSampleRate();
          newConfig = true;
        }else if(rxValue[1] == 'F' || rxValue[1] == 'f'){
          Ff = convertToFloat(rxValue);
          char out[32];
          snprintf(out, sizeof(out), "\nFf:%0.2f\n", Ff);
          write(out);
          setSampleRate();
          newConfig = true;
        }
      }else if(rxValue[0] == 'A' || rxValue[0] == 'a'){//Amplitude
        float a = convertToFloat(rxValue);
        if(a <= 1 && a >=0) A = a;
        char out[9];
        snprintf(out, sizeof(out), "\nA:%0.2f\n", A);
        write(out);
        newConfig = true;
      }else if (rxValue[0] == 'S' || rxValue[0] == 's') {//Sample rate
        newConfig = true;
        uint sr = convertToInt(rxValue);
        if(sr >= 96){
          pcm.SAMPLE_RATE = kHz96;
        }else if(sr >= 88){
          pcm.SAMPLE_RATE = kHz88_2;
        }else if(sr >= 48){
          pcm.SAMPLE_RATE = kHz48;
        }else if(sr >= 44){
          pcm.SAMPLE_RATE = kHz44_1;
        }else if(sr >= 32){
          pcm.SAMPLE_RATE = kHz32;
        }else if(sr >= 16){
          pcm.SAMPLE_RATE = kHz16;
        }else{
          pcm.SAMPLE_RATE = kHz8;
        }
        pcm.reset();
        char out[37];
        snprintf(out, sizeof(out), "\nQuantization: %0.2f, freq: 0-%0.2fHz\n", ((float)pcm.SAMPLE_RATE)/FFT_SIZE, ((float)pcm.SAMPLE_RATE)/2);
        write(out);
      }else if(rxValue[0] == 'G' || rxValue[0] == 'g'){//Ganho
        switch(rxValue[1]){
          case 'l':
          case 'L':
            mode = Gain_MonoL;
            newConfig = true;
          break;
          case 'r':
          case 'R':
            mode = Gain_MonoR;
            newConfig = true;
          break;
          case 'e':
          case 'E':
            mode = Gain_Estereo;
            newConfig = true;
          break;
          case 'c':
          case 'C':
            mode = Calib;
            newConfig = true;
          break;
          default:
            error = 1;
          break;
        }
      }else if (rxValue[0] == 'L' || rxValue[0] == 'l') {// Fuga (leak)
        if(rxValue[1] == 'L' || rxValue[1] == 'l'){
          mode = Fuga_LR;
          newConfig = true;
        }else if(rxValue[1] == 'R' || rxValue[1] == 'r'){
          mode = Fuga_RL;
          newConfig = true;
        }else{
          error = 1;
        }
      }else if(rxValue[0] == 'O' && rxValue[1] == 'N' || rxValue[0] == 'O' && rxValue[1] == 'n' || rxValue[0] == 'o' && rxValue[1] == 'n'){
        liga = true;
      }else{
        error = 1;
      }
    }else{
      error = 2;//Erro de string inválida
    }
  
    switch(error){//Envia a mensagem de erro via ble conforme o tipo de erro
      case 0:
        write("Ok");
      break;
      case 1:
        write("Comand error");
      break;
      case 2:
        write("String error");
      break;
      default:
        write("Unknown error");
    }
  }
}
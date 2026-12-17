#include "BLE_IO.h"
#include "Analisis.h"
#include "PCM.h"
#include "Constants.h"

BLE_IO ble;
Analisis ana;
PCM pcm;

void setup() {
  debugBegin(115200);
  pcm.begin();
  ble.begin("Gain_Analizer");
  ana.begin();

  xTaskCreate(
    [](void *pvParameters) {
      while (1) {
        loop();   // chama sua função loop() original
        vTaskDelay(1); // evita starvation da CPU
      }
    },
    "loopTaskCustom",   // nome da tarefa
    32768,              // tamanho da pilha em bytes (32 KB)
    NULL,               // parâmetro
    1,                  // prioridade (igual à tarefa loop padrão)
    NULL                // handle (opcional)
  );

  // Opcional: deletar a tarefa loop padrão (não obrigatório)
  vTaskDelete(NULL);   // deleta a tarefa que executa setup() e depois loop()
}

void dataPrint(char* txt, size_t txtSize, float freq, float magL, float phaseL, float magR, float phaseR) {
  char f[12], mL[12], phL[13], mR[12], phR[13];

  // Frequência
  if (freq < 1000.0f){
    snprintf(f, sizeof(f), "%06.2fHz", freq);
  }else{
    snprintf(f, sizeof(f), "%05.2fkHz", freq * 0.001f);
  }
  // Magnitude L
  if (std::isnan(magL)) {
    snprintf(mL, sizeof(mL), "-------");
    snprintf(phL, sizeof(phL), "----------");
  } else if (std::isinf(magL)) {
    snprintf(mL, sizeof(mL), magL > 0.0f ? "+Inf" : "-Inf");
    snprintf(phL, sizeof(phL), "----------");
  } else {
    snprintf(mL,  sizeof(mL),  "%+05.2fdb",  magL);
    snprintf(phL, sizeof(phL), "%+07.2fdeg", phaseL);
  }

  // Magnitude R
  if (std::isnan(magR)) {
    snprintf(mR, sizeof(mR), "-------");
    snprintf(phR, sizeof(phR), "----------");
  } else if (std::isinf(magR)) {
    snprintf(mR, sizeof(mR), magR > 0.0f ? "+Inf" : "-Inf");
    snprintf(phR, sizeof(phR), "----------");
  } else {
    snprintf(mR,  sizeof(mR),  "%+05.2fdb",  magR);
    snprintf(phR, sizeof(phR), "%+07.2fdeg", phaseR);
  }

  snprintf(txt, txtSize, "%s, %s, %s, %s, %s", f, mL, phL, mR, phR);
}

#ifdef CALIB_MATH
  void MathCalibPrint(const float f[FFT_SIZE/2], const float magL[FFT_SIZE/2], const float magR[FFT_SIZE/2]){
    static unsigned int counter = 0;
    static bool cal = true, est = true;

    if((ble.mode == Calib) && cal || (ble.mode == Gain_Estereo) && est){
      if(ble.mode == Calib)        cal = false;
      if(ble.mode == Gain_Estereo) est = false;      
      Serial.printf("%s%d = [", (ble.mode == Gain_Estereo)? "E":"C", counter);
        for(unsigned int i =0; i< FFT_SIZE/2 && i <= ana.limitter; i++){
          if (f[i] < 0.0f) continue;
          Serial.printf("%f %f %f;\n", f[i], magL[i], magR[i]);
        }
      Serial.println("]");
      if(!(cal || est)){
        counter++;
        cal = true;
        est = true;
      }
    }else{
      Serial.println("%mode_error");
    }
  }
#endif

void loop() {
  ble.loopBle();
  if(ble.liga){
    Signal<fftReturn>& gain = ana.getGain(ble.mode, ble.A, ble.Fi, ble.Ff, ble.newConfig);
    ble.newConfig = false;
    static char txt[512];
    for(int i = 0; i<512; i++) txt[i] = '\0';
    snprintf(txt, sizeof(txt), "Dominant Freq: L=%.2f R=%0.2f", gain.L.dominant, gain.R.dominant);
    ble.write(txt);
    snprintf(txt, sizeof(txt), "Gain RMS: L=%.2f R=%0.2f", gain.L.rms, gain.R.rms);
    ble.write(txt);
    ble.write("Freq, L_mag, L_phs, R_mag, R_phs");
    for(unsigned int i =0; i< FFT_SIZE/2 && i <= ana.limitter; i++){
      if (gain.L.freq[i] < 0.0f && gain.R.freq[i] < 0.0f) continue;
      dataPrint(txt, sizeof(txt), gain.L.freq[i], gain.L.mag[i], gain.L.phase[i], gain.R.mag[i], gain.R.phase[i]);
      ble.write(txt);
    }
    ble.liga = false;

    mathCalibPrint(gain.L.freq, gain.L.mag, gain.R.mag);
  }
}

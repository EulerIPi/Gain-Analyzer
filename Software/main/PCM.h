#ifndef PCM_H
#define PCM_H
#include <ESP_I2S.h>
#include <cmath>
#include <array>
#include <cstddef>
#include <numeric>

#include "Constants.h"
#include "MUX_in.h"


typedef enum SampleRates{
  kHz8    =  8000,
  kHz16   = 16000,
  kHz32   = 32000,
  kHz44_1 = 44100,
  kHz48   = 48000,
  kHz88_2 = 88200,
  kHz96   = 96000
};

typedef enum{
  Gain_Estereo,
  Gain_MonoL,
  Gain_MonoR,
  Calib,
  Fuga_LR,
  Fuga_RL
}PCM_Mode;

class PCM{
  private:
    MUX_in mux;//Objeto mux
    I2SClass i2s;
    size_t  RX_DMA_SIZE;
    uint8_t bps;
    uint32_t scaleFactor;
    float   scaleFactorInv;
    bool    mutaded = true;//true = mute, false = unmute
    
    void mute(bool st);
    void read();
    static inline int32_t readSample(const uint8_t* p, uint8_t bps);
  public:
    unsigned int ki = 0, kf = 0;
    SampleRates SAMPLE_RATE = kHz48; //Taxa de amostragem do PCM em Hz
    float outCalc[FFT_SIZE];
    float in[2][FFT_SIZE];
    bool  begin(i2s_data_bit_width_t bitWidth = I2S_DATA_BIT_WIDTH_32BIT, i2s_mode_t mode = I2S_MODE_STD, bool flt = false);
    void  reset(i2s_data_bit_width_t bitWidth = I2S_DATA_BIT_WIDTH_32BIT, i2s_mode_t mode = I2S_MODE_STD, bool flt = false);
    bool  WriteAndReadSignal(PCM_Mode mode, float A, float Fi, float Ff, unsigned int idx);
};

extern PCM pcm;

#endif
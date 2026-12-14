#include "PCM.h"

bool PCM::begin(i2s_data_bit_width_t bitWidth, i2s_mode_t mode, bool flt) {
  mux.begin();  //Inicia o mux
  i2s.setPins(BCLK_PIN, LCR_PIN, DOUT_PIN, DIN_PIN, MCLK_PIN);
  pinMode(MUTE_PIN, OUTPUT);
  pinMode(FLT_PIN, OUTPUT);
  digitalWrite(FLT_PIN, flt);
  mute(true);
  switch (bitWidth) {  // salva o número de bits com base no enumerador
    case I2S_DATA_BIT_WIDTH_8BIT:
      this->bps = 8;
      break;
    case I2S_DATA_BIT_WIDTH_16BIT:
      this->bps = 16;
      break;
    case I2S_DATA_BIT_WIDTH_24BIT:
      this->bps = 24;
      break;
    case I2S_DATA_BIT_WIDTH_32BIT:
      this->bps = 32;
      break;
    default:
      break;
  }
  RX_DMA_SIZE = 180 * bps * 2;
  scaleFactor = std::pow(2, this->bps - 1);
  scaleFactorInv = 1.0f / scaleFactor;
  return i2s.begin(mode, SAMPLE_RATE, bitWidth, I2S_SLOT_MODE_STEREO);
}

void PCM::reset(i2s_data_bit_width_t bitWidth, i2s_mode_t mode, bool flt){
  i2s.end();
  i2s.setPins(BCLK_PIN, LCR_PIN, DOUT_PIN, DIN_PIN, MCLK_PIN);
  switch (bitWidth) {  // salva o número de bits com base no enumerador
    case I2S_DATA_BIT_WIDTH_8BIT:
      this->bps = 8;
      break;
    case I2S_DATA_BIT_WIDTH_16BIT:
      this->bps = 16;
      break;
    case I2S_DATA_BIT_WIDTH_24BIT:
      this->bps = 24;
      break;
    case I2S_DATA_BIT_WIDTH_32BIT:
      this->bps = 32;
      break;
    default:
      break;
  }
  RX_DMA_SIZE = 180 * bps * 2;
  scaleFactor = std::pow(2, this->bps - 1);
  scaleFactorInv = 1.0f / scaleFactor;
  i2s.begin(mode, SAMPLE_RATE, bitWidth, I2S_SLOT_MODE_STEREO);
}

void PCM::mute(bool st) {  //true = mute;
  digitalWrite(MUTE_PIN, st);
  mutaded = st;
  delay(25);//Delay 25ms para esperar o PCM estabilizar
}

// Lê 1 amostra bps-bit little-endian com sinal
inline int32_t PCM::readSample(const uint8_t* p, uint8_t bps) {
  switch (bps) {
    case 8:  return (int32_t)(int8_t)p[0];
    case 16: return (int32_t)(int16_t)(p[0] | (p[1] << 8));
    case 24: {
      int32_t v = p[0] | (p[1] << 8) | (p[2] << 16);
      if (v & 0x00800000) v |= 0xFF000000;   // sign-extend 24 -> 32 bits
      return v;
    }
    case 32: return (int32_t)(p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24));
    default: return 0;
  }
}

void PCM::read() {
  int32_t buf[RX_DMA_SIZE / 4] = {0};
  if(i2s.readBytes((char*)buf, RX_DMA_SIZE)){
    const uint8_t  bytesPerSample = bps / 8;
    const size_t   nFrames        = RX_DMA_SIZE / (bytesPerSample * 2);
    const uint8_t* raw            = (const uint8_t*) buf;

    for (unsigned int i = 0; i < 2 * FFT_SIZE; i++) in[i % 2][i / 2] = 0.0f;

    for (size_t k = 0; k < FFT_SIZE; k++) {
      in[0][k] = (float) readSample(raw + (k * 2    ) * bytesPerSample, bps)*scaleFactorInv;
      in[1][k] = (float) readSample(raw + (k * 2 + 1) * bytesPerSample, bps)*scaleFactorInv;
    }
  }
}

/*
      |   Mux     PCM5102  PCM1808
Funçao|  L   R     L   R    L   R
------|----------------------------
gainE |  in  in    1   1    1   1
gainL |  in  out   1   1    1   1
gainR |  out in    1   1    1   1
calib |  out out   1   1    1   1
fugaLR|  in  in    1   0    1   1
fugaRL|  in  in    0   1    1   1
*/

bool PCM::WriteAndReadSignal(PCM_Mode mode, float A, float Fi, float Ff, unsigned int idx) {  //Coleta o sinal agendado

  if (Fi < 0.0f) Fi = -Fi;

  idx = idx % FFT_DIV;//Garante que idx não exceda FFT_DIV

  uint16_t periodSamples = 0;
  if (Ff <= 0.0f || Fi == Ff) {//caso de freqência unica
    if(idx != 0) return false;//Evita medir várias vezes a mesma frequência
    ki = (unsigned int)std::round(Fi * (float)FFT_SIZE / SAMPLE_RATE);
    kf = ki + 1;
    if (ki == 0) return false;                                 // sinal nulo (DC)
    periodSamples = (uint16_t)(FFT_SIZE / std::gcd((unsigned)ki, (unsigned)FFT_SIZE));
  } else {//caso de frequências multiplas
    if (Fi > Ff) {
      kf = (unsigned int)std::floor(Fi * (float)FFT_SIZE / SAMPLE_RATE);
      ki = (unsigned int)std::ceil (Ff * (float)FFT_SIZE / SAMPLE_RATE);
    } else {
      ki = (unsigned int)std::floor(Fi * (float)FFT_SIZE / SAMPLE_RATE);
      kf = (unsigned int)std::ceil (Ff * (float)FFT_SIZE / SAMPLE_RATE);
    }

    unsigned int ki_original = ki;
    ki += idx;
    if (kf <= ki) return false;

    unsigned int g = FFT_SIZE;
    for (unsigned int k = ki; k < kf && g > 1; k++) {
      if (((k - ki_original) % FFT_DIV) != idx) continue;   // só bins do passo
      unsigned int a = g, b = k;
      while (b) { unsigned int t = b; b = a % b; a = t; }
      g = a;
    }
    periodSamples = (uint16_t)(FFT_SIZE / g);
  }

  uint NUM_PERIODS = (uint)std::ceil((float)SAMPLE_RATE * TIME_TX / (float)periodSamples);
  
  //Calcula o sinal
  for (unsigned int i = 0; i < FFT_SIZE; i++) outCalc[i] = 0.0;  //Zera o outCalc
  for (unsigned int k = ki; k < kf; k += FFT_DIV) {
    const float constFreq = 2.0f * PI / FFT_SIZE;
    for (unsigned int t = 0; t < FFT_SIZE; t++) outCalc[t] += std::sin(k * t * constFreq);  // Calcula o sinal com as componentes de frequência
  }
  
  float maxOutCalc = 0.0f;                                       //Máximo do sinal calculado, é usado para normalização
  for (unsigned int i = 0; i <FFT_SIZE; i++) {
    if (outCalc[i] >= 0) {  //Salva o máximo para fazer normalização
      if (outCalc[i] >= maxOutCalc) maxOutCalc = outCalc[i];
    } else {
      if (-outCalc[i] >= maxOutCalc) maxOutCalc = -outCalc[i];
    }
  }

  std::vector<int32_t> outCalcInt;
  outCalcInt.resize(periodSamples);

  if (maxOutCalc <= 1e-12) {
    for (unsigned int i = 0; i < periodSamples; i++) outCalcInt[i] = 0;  //Se o módulo máximo é 0, então o sinal é 0
  } else {
    double constNorm1 = A / maxOutCalc;
    for (unsigned int i = 0; i < FFT_SIZE; i++) {
      outCalc[i] *= constNorm1;//Normaliza o sinal: (A/max)*sin
      if(i < periodSamples) outCalcInt[i] = scaleFactor * outCalc[i];  //Normaliza o sinal e converte para int32: scaleFactor * (A/max) * sin (Usa só um período de sinal)
    }
  }

  //Configura o mux:
  switch (mode) {
    case Gain_MonoL:  //O canal L é o que vem do dispositivo em teste e o R é o próprio sinal gerado
      mux.state(in_out);
    break;
    case Gain_MonoR:  //O canal R é o que vem do dispositivo em teste e o L é o próprio sinal gerado
      mux.state(out_in);
    break;
    case Calib:  //Ambos os canais recebem o próprio sinal gerado
      mux.state(out_out);
    break;
    default:  //mode == Gain_Estereo || mode == Fuga_LR || mode == Fuga_RL
      mux.state(in_in);
    break;
  }

  //Escreve e Lê
  mute(false);
  std::vector<int32_t> outCalcIntTX;
  outCalcIntTX.resize(2*periodSamples);

  switch (mode) {
    case Fuga_RL:  //Envia o sinal no canal R e tenta captar no L
      for (unsigned int i = 0; i < periodSamples; i++) {
        outCalcIntTX[2*i]     = 0.0f;
        outCalcIntTX[2*i + 1] = outCalcInt[i];
      }
    break;
    case Fuga_LR:  //Envia o sinal no canal L e tenta captar no R
      for (unsigned int i = 0; i < periodSamples; i++) {
        outCalcIntTX[2*i]     = outCalcInt[i];
        outCalcIntTX[2*i + 1] = 0.0f;
      }
    break;
    default:  //mode == Gain_Estereo || mode == Gain_MonoL || mode == Gain_MonoR || mode == Calib
      for (unsigned int i = 0; i < periodSamples; i++) {
        outCalcIntTX[2*i]     = outCalcInt[i];
        outCalcIntTX[2*i + 1] = outCalcInt[i];
      }
    break;
  }
  for(int i = 0; i<NUM_PERIODS; i++) i2s.write((uint8_t*)outCalcIntTX.data(), outCalcIntTX.size() * sizeof(int32_t));
  read();  //Lê, encontra a informação util e envia ela para a variável in

  
  /*for(int i = 0; i< FFT_SIZE; i++){//Emula o comportamento de um ganho unitário sem ruído caso necessário para teste
    in[0][i] = outCalc[i];
    in[1][i] = outCalc[i];
  }*/
  mute(true);
  return true;
}

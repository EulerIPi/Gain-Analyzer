#include "Analisis.h"

Analisis::Analisis():fft(FFT_SIZE){//Inicia tudo como vazio
  limitter = 0;
  for (unsigned int i = 0; i < FFT_SIZE/2; i++) {
    gainIntern.L.mag[i]   = 0.0f;
    gainIntern.L.phase[i] = 0.0f;
    gainIntern.R.mag[i]   = 0.0f;
    gainIntern.R.phase[i] = 0.0f;
  }
  gainIntern.L.rms = 0.0f;
  gainIntern.R.rms = 0.0f;
  fftLimiar = FFT_TRIGGER*FFT_SIZE/std::pow(2, 24+1);//24bits de resolução do PCM1808, não é o mesmo que bps do PCM.h
}

void Analisis::begin(){//Função vazia
}

//  Parâmetros:
//    n    : 2 ou 4  (seleciona o conjunto de coeficientes)
//    f_hz : frequência em Hz
//    Y    : magnitude C em db
//  Retorna:
//    Z    : magnitude E estimada em db

double Analisis::polyCalibGain(Chanel n, double f_hz, double gc){
  #ifdef CALIB_MATH
    return gc;
  #else
    const double u = (std::log10(f_hz) - polyCalibGainCoeficients.u0[n]) / polyCalibGainCoeficients.us[n];
    const double v = (gc - polyCalibGainCoeficients.v0[n]) / polyCalibGainCoeficients.vs[n];

    double z = 0.0;
    double u_pow = 1.0;
    for (int i = 0; i <= polyCalibGainCoeficients.DEG; ++i) {
      double inner = polyCalibGainCoeficients.C[n][i][polyCalibGainCoeficients.DEG];
      for (int j = polyCalibGainCoeficients.DEG - 1; j >= 0; --j) inner = inner * v + polyCalibGainCoeficients.C[n][i][j];
      z += u_pow * inner;
      u_pow *= u;
    }
    return z;
  #endif
}

static inline float quotientDb(float out, float in) {
  float lin;
  if(in < 1e-6f) return (out > 1e-6f)? INFINITY : NAN;// 1/0 -> infinito || 0/0 -> NAN
  lin = out/in;
  return (lin > 1e-6f)? 20.0f * log10f(lin) : -INFINITY; //Ganho linear 0 é -infinito em db
}

void Analisis::fftAnalisis(const float samples[FFT_SIZE], fftReturn &out){
  fft.setInput(samples, FFT_SIZE);// Load samples into FFT object
  fft.applyWindowHann();// Apply Hann window (reduces spectral leakage)
  fft.compute();

  kiss_fft_cpx* output = fft.getOutput();

  limitter = 20000 * ((float)FFT_SIZE) / pcm.SAMPLE_RATE;//Limita em 20kHz
  
  for (int i = pcm.ki; i < FFT_SIZE/2 && i < pcm.kf; i += FFT_DIV) {
    if(i <= limitter){
      float real   = output[i].r;
      float imag   = output[i].i;
      out.mag[i]   = sqrt(real * real + imag * imag);
      if(out.mag[i] <= fftLimiar && out.mag[i] >= -fftLimiar){//se estiver abaixo do limiar mínimo considera 0
        out.mag[i] = 0.0f;
      }else{//Se for sinal de verdade, aí calcula fase
        out.phase[i] = atan2(imag, real)*180/PI; // fase em radianos
        if(out.phase[i] > 180.0f){//Mapeia para -180° a 180°
          out.phase[i] -= 360.0f;
        }else if(out.phase[i] < -180.0f){
          out.phase[i] += 360.0f;
        }
      }
      out.freq[i]  = i * (((float)pcm.SAMPLE_RATE) / FFT_SIZE);
    }else{//Marca o resto de out como vazio
      out.mag[i]   =  0.0f;
      out.phase[i] =  0.0f;
      out.freq[i]  = -1.0f;
    }
  }
  out.rms = fft.rms();
}

void Analisis::calcGain(const float in[2][FFT_SIZE], PCM_Mode mode){
  switch(mode){
    case Fuga_RL://Fuga_LR e Gain_MonoL fazem exatamente a mesma análise
    case Gain_MonoL:
      fftAnalisis(in[0], inSignal);//Aplica FFT
      fftAnalisis(in[1], refSignal);
      for(unsigned int i = pcm.ki; i< FFT_SIZE/2 && i< pcm.kf; i += FFT_DIV){
        gainCalculated.L.mag[i]   = quotientDb(inSignal.mag[i], refSignal.mag[i]) - gainIntern.L.mag[i] + gainFeedback.R.mag[i];
        gainCalculated.L.phase[i] = inSignal.phase[i] - refSignal.phase[i];
        gainCalculated.R.phase[i] = 0.0f;
        gainCalculated.L.freq[i]  = refSignal.freq[i];
        gainCalculated.R.freq[i]  = refSignal.freq[i];
      }
      gainCalculated.L.rms        = quotientDb(inSignal.rms, refSignal.rms) - gainIntern.L.rms + gainFeedback.R.rms;
      gainCalculated.R.rms        = 0.0f;
    break;
    case Fuga_LR://Fuga_RL e Gain_MonoR fazem exatamente a mesma análise
    case Gain_MonoR:
      fftAnalisis(in[1], inSignal);//Aplica FFT
      fftAnalisis(in[0], refSignal);
      for(unsigned int i = pcm.ki; i< FFT_SIZE/2 && i< pcm.kf; i += FFT_DIV){
        gainCalculated.R.mag[i]   = quotientDb(inSignal.mag[i], refSignal.mag[i]) - gainIntern.R.mag[i] + gainFeedback.L.mag[i];
        gainCalculated.R.phase[i] = inSignal.phase[i] - refSignal.phase[i];
        gainCalculated.L.phase[i] = 0.0f;
        gainCalculated.R.freq[i]  = refSignal.freq[i];
        gainCalculated.L.freq[i]  = refSignal.freq[i];
      }
      gainCalculated.R.rms        = quotientDb(inSignal.rms, refSignal.rms) - gainIntern.R.rms + gainFeedback.L.rms;
      gainCalculated.L.rms        = 0.0f;
    break;
    case Gain_Estereo:
      fftAnalisis(in[0], inSignal);//Aplica FFT
      fftAnalisis(pcm.outCalc, refSignal);
      for(unsigned int i = pcm.ki; i< FFT_SIZE/2 && i< pcm.kf; i+=FFT_DIV){
        #ifdef CALIB_MATH
          gainCalculated.L.mag[i]   = quotientDb(inSignal.mag[i], refSignal.mag[i]);
          gainCalculated.L.phase[i] = inSignal.phase[i] - refSignal.phase[i];
          gainCalculated.L.rms      = quotientDb(inSignal.rms, refSignal.rms);
        #else
          gainCalculated.L.mag[i]   = quotientDb(inSignal.mag[i], refSignal.mag[i]) - gainIntern.L.mag[i];
          gainCalculated.L.phase[i] = inSignal.phase[i] - refSignal.phase[i]        - gainIntern.L.phase[i];
          gainCalculated.L.rms      = quotientDb(inSignal.rms, refSignal.rms)       - gainIntern.L.rms;
        #endif
        gainCalculated.L.freq[i]    = refSignal.freq[i];
      }

      fftAnalisis(in[1], inSignal);//Aplica FFT
      for(unsigned int i = pcm.ki; i< FFT_SIZE/2 && i< pcm.kf; i+=FFT_DIV){
        #ifdef CALIB_MATH
          gainCalculated.R.mag[i]   = quotientDb(inSignal.mag[i], refSignal.mag[i]);
          gainCalculated.R.phase[i] = inSignal.phase[i] - refSignal.phase[i];
          gainCalculated.R.rms      = quotientDb(inSignal.rms, refSignal.rms);
        #else
          gainCalculated.R.mag[i]   = quotientDb(inSignal.mag[i], refSignal.mag[i]) - gainIntern.R.mag[i];
          gainCalculated.R.phase[i] = inSignal.phase[i] - refSignal.phase[i]        - gainIntern.R.phase[i];
          gainCalculated.R.rms      = quotientDb(inSignal.rms, refSignal.rms)       - gainIntern.R.rms;
        #endif
        gainCalculated.R.freq[i]    = refSignal.freq[i];
      }

    break;
    case Calib:
      fftAnalisis(in[0], inSignal);//Aplica FFT
      fftAnalisis(pcm.outCalc, refSignal);
      for(unsigned int i = pcm.ki; i< FFT_SIZE/2 && i< pcm.kf; i+=FFT_DIV){
        gainFeedback.L.freq[i]    = refSignal.freq[i];
        gainFeedback.L.mag[i]     = quotientDb(inSignal.mag[i], refSignal.mag[i]);
        gainFeedback.L.phase[i]   = inSignal.phase[i] - refSignal.phase[i];

        gainIntern.L.freq[i]      = gainFeedback.L.freq[i];
        gainIntern.L.mag[i]       = polyCalibGain(CH_L, refSignal.freq[i], gainFeedback.L.mag[i]);
        gainIntern.L.phase[i]     = gainFeedback.L.phase[i];

        gainCalculated.L.mag[i]   = gainIntern.L.mag[i];
        gainCalculated.L.phase[i] = gainIntern.L.phase[i];
        gainCalculated.L.freq[i]  = gainIntern.L.freq[i];
      }
      gainFeedback.L.rms          = quotientDb(inSignal.rms, refSignal.rms);
      gainIntern.L.rms            = gainFeedback.L.rms;
      gainCalculated.L.rms        = gainIntern.L.rms;

      fftAnalisis(in[1], inSignal);//Aplica FFT
      for(unsigned int i = pcm.ki; i< FFT_SIZE/2 && i< pcm.kf; i+=FFT_DIV){
        gainFeedback.R.freq[i]    = refSignal.freq[i];
        gainFeedback.R.mag[i]     = quotientDb(inSignal.mag[i], refSignal.mag[i]);
        gainFeedback.R.phase[i]   = inSignal.phase[i] - refSignal.phase[i];

        gainIntern.R.freq[i]      = gainFeedback.R.freq[i];
        gainIntern.R.mag[i]       = polyCalibGain(CH_R, refSignal.freq[i], gainFeedback.R.mag[i]);
        gainIntern.R.phase[i]     = gainFeedback.R.phase[i];

        gainCalculated.R.mag[i]   = gainIntern.R.mag[i];
        gainCalculated.R.phase[i] = gainIntern.R.phase[i];
        gainCalculated.R.freq[i]  = gainIntern.R.freq[i];
      }
      gainFeedback.R.rms          = quotientDb(inSignal.rms, refSignal.rms);
      gainIntern.R.rms            = gainFeedback.R.rms;
      gainCalculated.R.rms        = gainIntern.R.rms;

    break;
    default:
      return;
  }
}

Signal<fftReturn>& Analisis::getGain(PCM_Mode mode, float A, float Fi, float Ff, bool preCalib){
  //Reseta o gainCalculated
  for(unsigned int i = 0; i< FFT_SIZE/2; i++){
    gainCalculated.L.mag[i]   =  0.0f;
    gainCalculated.R.mag[i]   =  0.0f;
    gainCalculated.L.phase[i] =  0.0f;
    gainCalculated.R.phase[i] =  0.0f;
    gainCalculated.L.freq[i]  = -1.0f;
    gainCalculated.R.freq[i]  = -1.0f;
  }
  gainCalculated.L.dominant   = -1.0f;
  gainCalculated.R.dominant   = -1.0f;
  gainCalculated.L.rms        =  0.0f;
  gainCalculated.R.rms        =  0.0f;

  if(preCalib && mode != Calib){//précalibração se necessário
    for(unsigned int idx = 0; idx<FFT_DIV; idx++){
      if(pcm.WriteAndReadSignal(Calib, A, Fi, Ff, idx)) calcGain(pcm.in, Calib);//faz o envio e coleta de sinal
    }    
  }

  for(unsigned int idx = 0; idx<FFT_DIV; idx++){
    if(pcm.WriteAndReadSignal(mode, A, Fi, Ff, idx)) calcGain(pcm.in, mode);//faz o envio e coleta de sinal
  }

  float gainAnt[2] = {-INFINITY, -INFINITY};
  float fac = (((float)pcm.SAMPLE_RATE) / FFT_SIZE);
  for(int i = 0; i<FFT_SIZE/2; i++){
    if(gainCalculated.L.mag[i] > gainAnt[0] && gainCalculated.L.freq[i] >= 0.0f){
      gainAnt[0] = gainCalculated.L.mag[i];
      gainCalculated.L.dominant = i * fac;
    }
    if(gainCalculated.R.mag[i] > gainAnt[1] && gainCalculated.R.freq[i] >= 0.0f){
      gainAnt[1] = gainCalculated.R.mag[i];
      gainCalculated.R.dominant = i * fac;
    }
  }
  return gainCalculated;
}
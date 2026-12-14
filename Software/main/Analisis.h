
#ifndef Analisis_H
#define Analisis_H

#include <KISS_FFT_Arduino.h> //Cuida da FFT
#include <cmath>

#include "PCM.h"        //Driver dos módulos de entrada e saída
#include "Constants.h"  //Armazena as constantes 



typedef struct fftReturn{// tipo que contém todas as características do sinal
  float freq[FFT_SIZE / 2]  = {-1.0f};
  float mag[FFT_SIZE / 2]   = {0.0f};
  float phase[FFT_SIZE / 2] = {0.0f};
  float dominant            =  0.0f ;
  float rms                 =  0.0f ;
};

class Analisis{
  private:
    KissFFT fft;//Objeto FFT
    Signal<fftReturn> gainIntern, gainFeedback;//Armazena o ganho interno Intern se refere ao ganho do ramo conectado ao DUT e Feedback é o ganho do ramo de automedição
    fftReturn inSignal, refSignal;//Objetos que armazenam as FFTs em calcGain()
    Signal<fftReturn> gainCalculated;//Objeto que armazena o ganho calculado
    float fftLimiar;
    void fftAnalisis(const float samples[FFT_SIZE], fftReturn &out);
    void calcGain(const float in[2][FFT_SIZE], PCM_Mode mode);
    enum Chanel{CH_L, CH_R};
    double polyCalibGain(Chanel n, double f_hz, double gc);
  public:
    unsigned int limitter;
    Analisis();
    void begin();
    Signal<fftReturn>& getGain(PCM_Mode mode, float A, float Fi, float Ff, bool preCalib = false);
};

extern Analisis ana;

#endif
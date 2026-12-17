#ifndef CONSTANTS_H
#define CONSTANTS_H
  #include <Arduino.h>

  //Configurações de FFT e PCM:
  #define FFT_SIZE      1024  //Tem que ser potência de 2
  #define FFT_DIV       8     //Define quantos ciclos de TX->RX->FFT (Potência de 2 entre 1 e FFT_SIZE/2)
  #define TIME_TX       1.0f  //Tempo de TX em segundos
  #define FFT_TRIGGER   1.0f  //Multiplicador que define o nível de 0 da fft (Baseado na resolução do PCM1808)

  //Pinos
  #define A_PIN 4
  #define B_PIN 3

  #define BCLK_PIN 6
  #define LCR_PIN 21
  #define DOUT_PIN 7
  #define DIN_PIN 1
  #define MCLK_PIN 0
  
  #define MUTE_PIN 10
  #define FLT_PIN 20

  #define DEBUG_ON//Ativa o debug serial, para desativar comente essa linha
  //#define CALIB_MATH//Ativa o modo calibração polinomial, para desativar comente essa linha

  //Modelo polinomial do ganho interno.
  constexpr struct{
    static constexpr int DEG = 4;

    double C[2][DEG+1][DEG+1] = {
      {
        { -4.925716e+01,  1.626132e+01, -1.741884e+00,  1.319899e+00,  9.045817e-01 },
        {  5.696682e-01, -7.905892e-01,  9.327268e-01,  1.671346e+00,  4.654302e-01 },
        { -1.223476e-03,  4.120080e-01,  9.526321e-01,  5.920601e-01,  8.656414e-02 },
        {  7.843401e-02,  2.415982e-01,  2.051906e-01,  9.540633e-02,  3.330904e-03 },
        {  1.160070e-02,  2.986171e-02,  1.320441e-02,  5.679119e-03, -3.157465e-04 }
      }, {
        { -4.924706e+01,  1.627778e+01, -1.881944e+00,  1.492772e+00,  9.963058e-01 },
        {  8.797990e-01, -9.104794e-01,  6.513792e-01,  2.001885e+00,  5.540087e-01 },
        { -8.063465e-02,  4.510922e-01,  1.035507e+00,  5.661799e-01,  1.668847e-01 },
        { -1.042536e-01,  2.435585e-01,  4.034395e-01, -9.941821e-03,  3.576516e-02 },
        { -2.142960e-02,  2.684698e-02,  5.381964e-02, -1.572897e-02,  4.113036e-03 }
      }
    };

    double u0[2] = {3.8701, 3.8701}, us[2] = {0.4229, 0.4229}, v0[2] = {-55.6622, -55.9000}, vs[2] = {15.2069, 15.2016};
  }polyCalibGainCoeficients;
  

  template<typename T> struct Signal { T L; T R; };//Para sinal stereo

  
  #ifdef CALIB_MATH
    #define debugBegin(...) Serial.begin(__VA_ARGS__)
    #define mathCalibPrint(...) MathCalibPrint(__VA_ARGS__)
    #define debugF(...)
    #define debug(...)
    #define debugLn(...)
  #else
    #define mathCalibPrint(...)
    #ifdef DEBUG_ON
      #define debugBegin(...) Serial.begin(__VA_ARGS__)
      #define debugF(...)     Serial.printf(__VA_ARGS__)
      #define debug(...)      Serial.print(__VA_ARGS__)
      #define debugLn(...)    Serial.println(__VA_ARGS__)
    #else
      #define debugBegin(...)
      #define debugF(...)
      #define debug(...)
      #define debugLn(...)
    #endif
  #endif
#endif
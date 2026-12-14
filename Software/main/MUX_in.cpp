#include "MUX_in.h"

void MUX_in::begin(){
  pinMode(A_PIN, OUTPUT);
  pinMode(B_PIN, OUTPUT);
  state(out_out);
}

void MUX_in::state(State_MUX st){
  stAtu = st;
  digitalWrite(A_PIN, stAtu & 0x01);
  digitalWrite(B_PIN, stAtu >> 1);
}

State_MUX MUX_in::state(){
  return stAtu;
}
#ifndef MUX_in_H
#define MUX_in_H
#include "Constants.h"

typedef enum{
  //L R
  in_out,
  out_in,
  in_in,
  out_out
}State_MUX;

class MUX_in{
  private:
    State_MUX stAtu = out_out;
  public:
    void begin();
    void state(State_MUX st);
    State_MUX state();
};

#endif
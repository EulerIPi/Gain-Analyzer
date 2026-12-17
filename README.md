# Audio Gain Analyzer / Analisador de Ganho de Áudio

> Bilingual README — English first, then Português.  
> README bilíngue — inglês primeiro, depois português.

---

# English

# Audio Gain Analyzer

A two-channel audio measurement instrument based on the **ESP32-C3 Super Mini**. It generates test signals, routes them through a device under test (DUT), acquires the returned audio, and calculates the DUT's gain and phase response.

The analyzer is intended for audio equipment with analog inputs and outputs, including amplifiers, preamplifiers, filters, equalizers, and other signal-processing devices. The practical limits are determined by the analyzer's analog input/output stages and by the signal levels used during the test.

> **Electrical safety:** The input attenuator must be adjusted so that the signal reaching the ADC remains within the hardware's permitted input range. Calibration corrects measurement response; it does **not** protect the ADC from overvoltage. The supplied project files do not specify a complete set of maximum input/output voltage ratings, so verify those limits from the finalized circuit and component datasheets before connecting equipment with high-level outputs.

## Features

- Two-channel (left/right) gain measurement.
- Stereo and individual-channel measurement modes.
- Gain magnitude in dB and relative phase in degrees.
- RMS gain measurement.
- Left-to-right and right-to-left crosstalk tests.
- Internally generated multi-tone test signal.
- FFT-based analysis with a Hann window.
- BLE control and measurement reporting through a UART-like GATT service.
- Adjustable input attenuation, with an internal calibration procedure to compensate for its current setting.
- An offline polynomial calibration workflow for compensating for channel and frequency-dependent differences in the analyzer's own analog paths.

## System overview

The signal path is:

```text
                 Audio analyzer                         Device under test
        +--------------------------------+             +--------------------+
        |                                |             |                    |
        |  ESP32-C3                       |             |                    |
        |     |                           |             |                    |
        |     +--> PCM5102A DAC ----------+-- Lout ----> input L             |
        |     |                           +-- Rout ----> input R             |
        |     |                                         |                    |
        |     +<-- PCM1808 ADC <--- Lin <--------------- output L            |
        |                         Rin <----------------- output R            |
        |                                |             |                    |
        |  Analog mux and input          |             +--------------------+
        |  attenuation stage             |
        +--------------------------------+

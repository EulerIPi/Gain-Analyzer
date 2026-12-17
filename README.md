# Audio Gain Analyzer / Analisador de Ganho de Áudio

**ESP32-C3 Super Mini · PCM5102A · PCM1808 · I²S · FFT · Bluetooth Low Energy (BLE)**

[English](#english) · [Português (Brasil)](#português-brasil)

---

# English

## Overview

The **Audio Gain Analyzer** is a two-channel audio measurement instrument based on the **ESP32-C3 Super Mini**. It generates test signals, routes them through a device under test (DUT), acquires the returned audio, and calculates the DUT's gain and phase response.

The analyzer is intended for audio equipment with analog inputs and outputs, including amplifiers, preamplifiers, filters, equalizers, and other signal-processing devices. It can be used with different types of audio equipment as long as the signal levels remain within the electrical limits of the analyzer's output and input stages. The input attenuator allows higher-level DUT outputs to be measured when it is adjusted appropriately.

> **Electrical safety:** Adjust the input attenuator so that the signal reaching the ADC remains within the hardware's permitted input range. Calibration corrects the measurement response; it does **not** protect the ADC from overvoltage. The supplied project files do not specify a complete set of maximum input/output voltage ratings. Verify these limits from the finalized circuit and component datasheets before connecting equipment with high-level outputs.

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
- Offline polynomial calibration to compensate for channel- and frequency-dependent differences in the analyzer's own analog paths.

## System overview

The analyzer generates the stimulus, sends it to the DUT through its outputs, and measures the DUT's returned signal through its inputs.

```text
                  AUDIO GAIN ANALYZER                       DEVICE UNDER TEST
        +----------------------------------------+       +-----------------------+
        |                                        |       |                       |
        |  ESP32-C3                              |       |                       |
        |     |                                  |       |                       |
        |     +--> PCM5102A DAC --> analog out --+--Lout-> DUT left input        |
        |                               |        +--Rout-> DUT right input       |
        |                               |                |                       |
        |     +<-- PCM1808 ADC <-- analog in --+-- Lin <--- DUT left output       |
        |                               |      +-- Rin <--- DUT right output     |
        |                                        |       |                       |
        |  Analog multiplexer and input          |       +-----------------------+
        |  attenuation stage                     |
        +----------------------------------------+
```

### Connections

The analyzer has pressure terminals marked `GND`, `Lin`, `Rin`, `GND`, `Lout`, and `Rout`.

| Analyzer terminals | Connection |
|---|---|
| `Lout`, `Rout` | DUT left and right inputs |
| `Lin`, `Rin` | DUT left and right outputs |
| `GND` | Common audio ground |

Connect the analyzer's outputs to the DUT inputs and the DUT outputs back to the analyzer inputs. The analyzer generates the stimulus; it is not intended to be driven by an external signal generator during normal measurements.

### Main hardware blocks

| Block | Purpose |
|---|---|
| ESP32-C3 Super Mini | Control, BLE communication, I²S streaming, and signal processing |
| PCM5102A | Stereo audio DAC / test-signal output |
| PCM1808 | Stereo audio ADC / DUT output acquisition |
| CD4052-based analog multiplexer | Selects internal calibration paths or DUT signal paths |
| Input attenuation potentiometer | Reduces the DUT output level before ADC acquisition |

The input attenuation potentiometer is part of the measurement path. Its position affects the measured gain and must be recalibrated whenever it is changed. The multiplexer selects the internal calibration path, allowing operational calibration without disconnecting the DUT.

## Measurement modes

| BLE command | Mode | Description |
|---|---|---|
| `GE` | Stereo gain | Measures the left and right DUT channels simultaneously. |
| `GL` | Left-channel gain | Measures the DUT's left channel while using the other channel as the internal reference path. |
| `GR` | Right-channel gain | Measures the DUT's right channel while using the other channel as the internal reference path. |
| `GC` | Internal calibration | Measures the analyzer's internal path to account for the current input attenuator setting. |
| `LL` | Left-to-right crosstalk | Sends the stimulus through the left output and measures leakage on the right channel. |
| `LR` | Right-to-left crosstalk | Sends the stimulus through the right output and measures leakage on the left channel. |

For gain measurements, the firmware reports frequency-dependent magnitude and phase, as well as an RMS gain value. The reported **dominant frequency** is the frequency bin with the largest calculated gain magnitude; it is not necessarily the strongest frequency component in the DUT's output spectrum.

## Signal generation and analysis

The firmware generates a sinusoidal multi-tone signal whose frequency components cover the selected frequency interval. The signal is normalized to the amplitude parameter `A` and sent through the DAC using I²S. The ADC captures the returned stereo signal, which is analyzed using a 1024-point FFT and a Hann window.

Current signal-processing settings in `Constants.h` include:

| Setting | Current value | Meaning |
|---|---:|---|
| `FFT_SIZE` | `1024` | FFT length |
| `FFT_DIV` | `8` | Number of interleaved transmit/acquisition/analysis groups |
| `TIME_TX` | `1.0` | Target transmit duration used by the signal-generation routine, in seconds |
| `FFT_TRIGGER` | `1.0` | FFT magnitude threshold factor, based on the PCM1808's 24-bit resolution |

The firmware supports these I²S sample rates:

- 8 kHz
- 16 kHz
- 32 kHz
- 44.1 kHz
- 48 kHz
- 88.2 kHz
- 96 kHz

The analysis routine is limited to **20 kHz**. The frequency-bin spacing is determined by the selected sample rate and FFT size (`sample rate / 1024`). When `Fi` or `Ff` is changed, the firmware automatically selects a sample rate based on the upper frequency limit. The sample rate can also be selected explicitly with the `S` command.

## Calibration

There are two distinct calibration procedures. They solve different problems and should not be treated as interchangeable.

### 1. Operational calibration: input attenuator compensation

This calibration is performed by the analyzer itself during operation. It measures the internal signal path at the current attenuator setting and uses that measurement to correct the subsequent DUT gain result.

The analog multiplexer selects the internal calibration route, so the DUT does not need to be disconnected. The firmware can also perform a pre-calibration when a new measurement configuration is flagged. However, physically turning the potentiometer does not itself notify the firmware.

**After changing the input attenuation potentiometer, explicitly run the internal calibration before relying on a new measurement.** The BLE sequence is:

1. Send `GC` to select internal calibration mode.
2. Send `ON` to run the calibration.
3. Select the desired measurement mode (`GE`, `GL`, or `GR`).
4. Send `ON` to perform the measurement.

The input attenuator must be set to a safe level **before** the signal is applied. Calibration is not an overvoltage protection mechanism.

### 2. Polynomial calibration: correcting the analyzer's analog response

The polynomial calibration is a hardware-characterization procedure, normally performed after assembling or changing the analog hardware. It models channel- and frequency-dependent differences caused by component tolerances, PCB traces, and the analyzer's internal signal paths.

The MATLAB/Octave script `calibPoli.m` fits a two-dimensional polynomial for each channel. Its inputs are paired calibration blocks:

- `Ck`: data measured in internal calibration mode.
- `Ek`: data measured in stereo mode with the analyzer outputs looped back to its inputs.

The fitted model uses frequency (`log10(f)`) and the raw gain measurement as independent variables. The generated coefficients are then used by the firmware to correct the internal gain estimate.

#### Data collection procedure

1. Open `Constants.h` and enable `CALIB_MATH` by uncommenting its `#define`.
2. Upload this calibration build to the ESP32-C3.
3. Connect the analyzer's left output to its left input and its right output to its right input using loopback jumpers.
4. Connect to the analyzer over BLE. Choose the frequency range and amplitude that will be used for all calibration runs. Keep the frequency settings identical for every run so that all data blocks have matching frequency bins.
5. At the first potentiometer position, select `GC` and send `ON`. The firmware prints a `C0` data block to the serial output.
6. Without changing the potentiometer position or frequency settings, select `GE` and send `ON`. The firmware prints the matching `E0` block.
7. Change the input attenuator potentiometer to another position and repeat the pair: `GC` + `ON`, followed by `GE` + `ON`. The firmware will produce `C1`/`E1`, then `C2`/`E2`, and so on.
8. Repeat at as many potentiometer positions as practical. More well-distributed calibration points generally provide a better description of the attenuator's operating range.
9. Copy the serial output containing the `Ck` and `Ek` blocks into a text file named `medidas.txt`, in the same directory as `calibPoli.m`.

The current firmware calibration output contains rows with three columns:

```text
frequency_Hz  left_magnitude_dB  right_magnitude_dB;
```

The `calibPoli.m` script checks that the frequency vectors and row counts match between the paired blocks. Do not change `Fi`, `Ff`, or the sample-rate configuration partway through a data-collection session.

#### Fitting and installing the polynomial

1. Open GNU Octave or MATLAB in the directory containing `calibPoli.m` and `medidas.txt`.
2. Run `calibPoli.m`.
3. Review the reported point count, R², RMSE, and the generated channel plots. These values describe the fit to the collected calibration data; they are not an independent accuracy certification.
4. Copy the generated `polyCalibGainCoeficients` structure.
5. In `Constants.h`, replace the existing `polyCalibGainCoeficients` definition with the generated structure. Keep only one definition.
6. Disable `CALIB_MATH`, rebuild, and upload the normal firmware.
7. Remove the loopback jumpers before connecting the DUT.

> **Source-code note:** The generated text in `calibPoli.m` currently prints a comment that refers to inserting the structure before `polyCalibGain()` in `Analisis.cpp`. In the supplied project layout, the active coefficient object is defined in `Constants.h`; replace that existing definition rather than leaving duplicate definitions in both files.

## BLE interface

The device advertises with the name:

```text
Gain_Analizer
```

The firmware implements a UART-like BLE GATT service using these UUIDs:

| GATT attribute | UUID | Direction |
|---|---|---|
| UART service | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` | — |
| RX characteristic | `6E400002-B5A3-F393-E0A9-E50E24DCCA9E` | Client writes commands to the analyzer |
| TX characteristic | `6E400003-B5A3-F393-E0A9-E50E24DCCA9E` | Analyzer sends notifications to the client |

Use a generic BLE UART/GATT terminal application that supports writing to the RX characteristic and subscribing to notifications from the TX characteristic. No dedicated desktop or mobile application is included in the current project.

### Commands

Commands are sent as text through the RX characteristic. Most command prefixes accept lowercase variants; use the uppercase command forms shown below for predictable behavior, especially `ON`.

| Command | Argument | Function |
|---|---|---|
| `Fi` | Frequency in Hz | Sets the first frequency limit. |
| `Ff` | Frequency in Hz | Sets the second frequency limit. |
| `A` | `0` to `1` | Sets the normalized test-signal amplitude. Values outside this range are not applied. |
| `S` | Sample-rate selector | Selects a sample rate explicitly. |
| `GE` | — | Selects stereo gain mode. |
| `GL` | — | Selects left-channel gain mode. |
| `GR` | — | Selects right-channel gain mode. |
| `GC` | — | Selects internal calibration mode. |
| `LL` | — | Selects left-to-right crosstalk mode. |
| `LR` | — | Selects right-to-left crosstalk mode. |
| `ON` | — | Starts the selected measurement. |

For `S`, the firmware maps integer selectors as follows:

| Command | Selected sample rate |
|---|---:|
| `S8` | 8 kHz |
| `S16` | 16 kHz |
| `S32` | 32 kHz |
| `S44` | 44.1 kHz |
| `S48` | 48 kHz |
| `S88` | 88.2 kHz |
| `S96` | 96 kHz |

Example sequence for a stereo sweep from 100 Hz to 20 kHz with a normalized amplitude of 0.5:

```text
Fi 100
Ff 20000
A 0.5
GE
ON
```

For a single-frequency measurement, set `Fi` to the desired frequency and set `Ff` to the same value, or set `Ff` to zero. The generated signal is then a single tone rather than a multi-tone sweep.

### Measurement notifications

After a measurement, the analyzer sends notifications containing:

1. The frequency associated with the largest calculated gain magnitude for each channel.
2. The left and right RMS gain values.
3. A frequency table with the following fields:

```text
Freq, L_mag, L_phs, R_mag, R_phs
```

Magnitudes and RMS values are expressed in dB; phases are expressed in degrees. Undefined or infinite magnitude values may be printed as `-------`, `+Inf`, or `-Inf`.

## Firmware configuration and pin assignments

The current GPIO assignments are defined in `Constants.h`:

| Signal | GPIO |
|---|---:|
| Multiplexer select A | 4 |
| Multiplexer select B | 3 |
| I²S BCLK | 6 |
| I²S LRCLK (`LCR_PIN`) | 21 |
| I²S data out (`DOUT_PIN`) | 7 |
| I²S data in (`DIN_PIN`) | 1 |
| I²S MCLK | 0 |
| DAC mute control | 10 |
| Filter control (`FLT_PIN`) | 20 |

These are the assignments in the supplied firmware, not a guarantee that every ESP32-C3 Super Mini board variant exposes them in the same way. Check the target board pinout before wiring or changing the PCB.

## Source files

| File | Responsibility |
|---|---|
| `main.ino` | Initializes the hardware and BLE server, runs the main task, starts measurements, and formats output. |
| `BLE_IO.h` / `BLE_IO.cpp` | BLE GATT UART service, command parsing, and notification transmission. |
| `PCM.h` / `PCM.cpp` | I²S setup, test-signal generation, audio acquisition, and analog-mux mode selection. |
| `Analisis.h` / `Analisis.cpp` | FFT processing, gain/phase/RMS calculations, and calibration correction. |
| `MUX_in.h` / `MUX_in.cpp` | Control of the analog multiplexer. |
| `Constants.h` | FFT parameters, GPIO assignments, debug/calibration switches, and polynomial coefficients. |
| `calibPoli.m` | Offline polynomial fitting from `medidas.txt` using GNU Octave or MATLAB. |
| KiCad schematic | Hardware reference for the analog and digital circuitry. |

## Build and upload

The provided source files do not include a pinned build manifest or exact dependency versions. The firmware uses:

- An Arduino environment for the ESP32-C3, with a core that provides `ESP_I2S.h` and the ESP32 FreeRTOS integration.
- A compatible BLE implementation that provides `NimBLEDevice.h`.
- The Arduino KISS FFT library or compatible package that provides `KISS_FFT_Arduino.h`.

General procedure:

1. Install Arduino IDE and the Espressif ESP32 board support package.
2. Install or enable compatible libraries for the headers listed above.
3. Keep the `.ino`, `.cpp`, and `.h` files together in the sketch directory, preserving the include names used by the source code (for example, `Analisis.h` and `Constants.h`).
4. Select an ESP32-C3 board definition compatible with the ESP32-C3 Super Mini hardware.
5. Select the correct serial port, compile, and upload.
6. The firmware initializes the serial interface at **115200 baud**. The normal build enables serial debug output through `DEBUG_ON` in `Constants.h`.

The exact board package and library versions should be pinned in the repository once the project has a verified, reproducible build configuration.

## Current limitations and considerations

- The project files do not define a complete numeric specification for maximum input voltage, output voltage, input impedance, or measurement accuracy. These values should be documented from the finalized hardware design before the analyzer is used as a reference instrument.
- The input attenuator must be recalibrated after every physical adjustment. Calibration does not make an electrically unsafe signal safe for the ADC.
- The polynomial model is specific to the assembled analyzer. Recalibrate after significant hardware changes, including component replacement or changes to the analog signal path.
- Polynomial calibration uses magnitude data to model the gain response. The operational calibration also records the internal phase response; the stereo calculation subtracts that phase correction. The mono-mode calculations currently report the direct phase difference between their measured and reference channels.
- A dedicated graphical application is not part of the current project; interaction is through a compatible BLE GATT UART terminal.
- The supplied code does not include a dependency lockfile or a pinned toolchain configuration.

## License

No license file was included with the supplied project files. Add a `LICENSE` file before distributing the repository or granting permissions for reuse.

---

# Português (Brasil)

## Visão geral

O **Analisador de Ganho de Áudio** é um instrumento de medição de áudio de dois canais baseado no **ESP32-C3 Super Mini**. Ele gera sinais de teste, encaminha esses sinais ao dispositivo sob teste (DUT), adquire o áudio de retorno e calcula a resposta de ganho e fase do equipamento.

O analisador foi projetado para equipamentos de áudio com entradas e saídas analógicas, incluindo amplificadores, pré-amplificadores, filtros, equalizadores e outros dispositivos de processamento de sinais. Ele pode ser usado com diferentes tipos de equipamentos de áudio, desde que os níveis dos sinais respeitem os limites elétricos dos estágios de entrada e saída do analisador. O potenciômetro de atenuação permite medir saídas do DUT com níveis mais elevados, desde que seja ajustado adequadamente.

> **Segurança elétrica:** Ajuste o potenciômetro de atenuação para que o sinal que chega ao ADC permaneça dentro da faixa de entrada permitida pelo hardware. A calibração corrige a resposta da medição; ela **não** protege o ADC contra sobretensão. Os arquivos fornecidos não especificam todos os limites máximos de tensão de entrada e saída. Antes de conectar equipamentos com sinais de maior amplitude, verifique esses limites no circuito finalizado e nos datasheets dos componentes.

## Recursos

- Medição de ganho em dois canais (esquerdo/direito).
- Modos de medição estéreo e de canais individuais.
- Magnitude do ganho em dB e fase relativa em graus.
- Medição de ganho RMS.
- Testes de diafonia (*crosstalk*) da esquerda para a direita e da direita para a esquerda.
- Sinal de teste multissenoidal gerado internamente.
- Análise por FFT com janela de Hann.
- Controle e transmissão dos resultados por BLE, usando um serviço GATT semelhante a uma UART.
- Atenuação de entrada ajustável, com procedimento de calibração interna para compensar seu ajuste atual.
- Calibração polinomial offline para compensar diferenças dependentes do canal e da frequência nos próprios caminhos analógicos do analisador.

## Visão geral do sistema

O analisador gera o sinal de teste, envia-o ao DUT por suas saídas e mede o sinal retornado pelo equipamento através de suas entradas.

```text
                  ANALISADOR DE GANHO DE ÁUDIO                DISPOSITIVO SOB TESTE
        +----------------------------------------+       +-----------------------+
        |                                        |       |                       |
        |  ESP32-C3                              |       |                       |
        |     |                                  |       |                       |
        |     +--> DAC PCM5102A --> saída analógica+--Lout-> entrada esquerda     |
        |                                |       +--Rout-> entrada direita       |
        |                                |               |                       |
        |     +<-- ADC PCM1808 <-- entrada analógica+--Lin <--- saída esquerda    |
        |                                |        +--Rin <--- saída direita      |
        |                                        |       |                       |
        |  Multiplexador analógico e estágio     |       +-----------------------+
        |  de atenuação de entrada              |
        +----------------------------------------+
```

### Conexões

O analisador possui bornes de pressão identificados como `GND`, `Lin`, `Rin`, `GND`, `Lout` e `Rout`.

| Bornes do analisador | Conexão |
|---|---|
| `Lout`, `Rout` | Entradas esquerda e direita do DUT |
| `Lin`, `Rin` | Saídas esquerda e direita do DUT |
| `GND` | Terra de áudio comum |

Conecte as saídas do analisador às entradas do DUT e as saídas do DUT de volta às entradas do analisador. O analisador gera o sinal de estímulo; durante as medições normais, ele não deve ser alimentado por um gerador de sinais externo.

### Principais blocos de hardware

| Bloco | Função |
|---|---|
| ESP32-C3 Super Mini | Controle, comunicação BLE, transmissão I²S e processamento de sinais |
| PCM5102A | DAC de áudio estéreo / saída do sinal de teste |
| PCM1808 | ADC de áudio estéreo / aquisição das saídas do DUT |
| Multiplexador analógico baseado no CD4052 | Seleciona os caminhos de calibração interna ou os caminhos de sinal do DUT |
| Potenciômetro de atenuação de entrada | Reduz o nível da saída do DUT antes da aquisição pelo ADC |

O potenciômetro de atenuação de entrada faz parte do caminho de medição. Sua posição afeta o ganho medido e deve ser recalibrada sempre que for alterada. O multiplexador seleciona o caminho de calibração interna, permitindo realizar a calibração operacional sem desconectar o DUT.

## Modos de medição

| Comando BLE | Modo | Descrição |
|---|---|---|
| `GE` | Ganho estéreo | Mede simultaneamente os canais esquerdo e direito do DUT. |
| `GL` | Ganho do canal esquerdo | Mede o canal esquerdo do DUT usando o outro canal como caminho de referência interna. |
| `GR` | Ganho do canal direito | Mede o canal direito do DUT usando o outro canal como caminho de referência interna. |
| `GC` | Calibração interna | Mede o caminho interno do analisador para compensar o ajuste atual do potenciômetro de atenuação. |
| `LL` | Diafonia da esquerda para a direita | Envia o estímulo pela saída esquerda e mede o vazamento no canal direito. |
| `LR` | Diafonia da direita para a esquerda | Envia o estímulo pela saída direita e mede o vazamento no canal esquerdo. |

Nas medições de ganho, o firmware informa a magnitude e a fase em função da frequência, além de um valor de ganho RMS. A **frequência dominante** informada é o bin de frequência com a maior magnitude de ganho calculada; ela não é necessariamente a componente de frequência mais intensa no espectro de saída do DUT.

## Geração e análise do sinal

O firmware gera um sinal multissenoidal cujas componentes de frequência cobrem o intervalo selecionado. O sinal é normalizado pelo parâmetro de amplitude `A` e enviado pelo DAC usando I²S. O ADC adquire o sinal estéreo de retorno, que é analisado por uma FFT de 1024 pontos com janela de Hann.

As configurações atuais de processamento em `Constants.h` incluem:

| Configuração | Valor atual | Significado |
|---|---:|---|
| `FFT_SIZE` | `1024` | Comprimento da FFT |
| `FFT_DIV` | `8` | Número de grupos intercalados de transmissão/aquisição/análise |
| `TIME_TX` | `1.0` | Duração-alvo da transmissão usada pela rotina de geração do sinal, em segundos |
| `FFT_TRIGGER` | `1.0` | Fator do limiar de magnitude da FFT, baseado na resolução de 24 bits do PCM1808 |

O firmware oferece as seguintes taxas de amostragem I²S:

- 8 kHz
- 16 kHz
- 32 kHz
- 44,1 kHz
- 48 kHz
- 88,2 kHz
- 96 kHz

A rotina de análise é limitada a **20 kHz**. O espaçamento entre os bins de frequência é determinado pela taxa de amostragem selecionada e pelo tamanho da FFT (`taxa de amostragem / 1024`). Quando `Fi` ou `Ff` é alterado, o firmware seleciona automaticamente uma taxa de amostragem com base no limite superior de frequência. A taxa de amostragem também pode ser selecionada explicitamente pelo comando `S`.

## Calibração

Existem dois procedimentos de calibração distintos. Eles resolvem problemas diferentes e não devem ser tratados como intercambiáveis.

### 1. Calibração operacional: compensação do potenciômetro de atenuação

Essa calibração é realizada pelo próprio analisador durante a operação. Ela mede o caminho interno de sinal na posição atual do potenciômetro de atenuação e usa essa medição para corrigir o resultado de ganho subsequente do DUT.

O multiplexador analógico seleciona o caminho interno de calibração, portanto não é necessário desconectar o DUT. O firmware também pode executar uma pré-calibração quando uma nova configuração de medição é sinalizada. Entretanto, o simples ato de girar fisicamente o potenciômetro não informa essa alteração ao firmware.

**Depois de alterar o potenciômetro de atenuação de entrada, execute explicitamente a calibração interna antes de confiar em uma nova medição.** A sequência BLE é:

1. Envie `GC` para selecionar o modo de calibração interna.
2. Envie `ON` para executar a calibração.
3. Selecione o modo de medição desejado (`GE`, `GL` ou `GR`).
4. Envie `ON` para realizar a medição.

O potenciômetro de atenuação deve estar ajustado para um nível seguro **antes** da aplicação do sinal. A calibração não é um mecanismo de proteção contra sobretensão.

### 2. Calibração polinomial: correção da resposta analógica do analisador

A calibração polinomial é um procedimento de caracterização do hardware, normalmente realizado após a montagem ou alteração do hardware analógico. Ela modela diferenças dependentes do canal e da frequência causadas pelas tolerâncias dos componentes, pelas trilhas da placa e pelos caminhos analógicos internos do analisador.

O script MATLAB/Octave `calibPoli.m` ajusta um polinômio bidimensional para cada canal. Suas entradas são blocos de calibração pareados:

- `Ck`: dados medidos no modo de calibração interna.
- `Ek`: dados medidos no modo estéreo, com as saídas do analisador conectadas em loop às suas entradas.

O modelo ajustado usa a frequência (`log10(f)`) e o ganho bruto medido como variáveis independentes. Os coeficientes gerados são então utilizados pelo firmware para corrigir a estimativa de ganho interno.

#### Procedimento de coleta de dados

1. Abra `Constants.h` e habilite `CALIB_MATH`, removendo o comentário da linha `#define`.
2. Grave no ESP32-C3 esta versão do firmware para calibração.
3. Conecte a saída esquerda do analisador à sua entrada esquerda e a saída direita à sua entrada direita, usando jumpers de loopback.
4. Conecte-se ao analisador por BLE. Escolha a faixa de frequência e a amplitude que serão usadas em todas as coletas. Mantenha as configurações de frequência idênticas em todas as execuções, para que todos os blocos de dados tenham os mesmos bins de frequência.
5. Na primeira posição do potenciômetro, selecione `GC` e envie `ON`. O firmware imprimirá um bloco de dados `C0` na saída serial.
6. Sem alterar a posição do potenciômetro nem as configurações de frequência, selecione `GE` e envie `ON`. O firmware imprimirá o bloco correspondente `E0`.
7. Altere a posição do potenciômetro de atenuação e repita o par: `GC` + `ON`, seguido de `GE` + `ON`. O firmware produzirá `C1`/`E1`, depois `C2`/`E2` e assim por diante.
8. Repita o processo em tantas posições do potenciômetro quanto for prático. Em geral, pontos de calibração mais numerosos e bem distribuídos descrevem melhor a faixa de operação do atenuador.
9. Copie a saída serial que contém os blocos `Ck` e `Ek` para um arquivo de texto chamado `medidas.txt`, no mesmo diretório de `calibPoli.m`.

A saída atual do firmware para calibração contém linhas com três colunas:

```text
frequency_Hz  left_magnitude_dB  right_magnitude_dB;
```

O script `calibPoli.m` verifica se os vetores de frequência e a quantidade de linhas correspondem entre os blocos pareados. Não altere `Fi`, `Ff` nem a configuração da taxa de amostragem durante uma sessão de coleta de dados.

#### Ajuste e instalação do polinômio

1. Abra o GNU Octave ou MATLAB no diretório que contém `calibPoli.m` e `medidas.txt`.
2. Execute `calibPoli.m`.
3. Analise a quantidade de pontos informada, o R², o RMSE e os gráficos gerados para cada canal. Esses valores descrevem o ajuste aos dados de calibração coletados; não constituem uma certificação independente de exatidão.
4. Copie a estrutura `polyCalibGainCoeficients` gerada.
5. Em `Constants.h`, substitua a definição existente de `polyCalibGainCoeficients` pela estrutura gerada. Mantenha apenas uma definição.
6. Desabilite `CALIB_MATH`, compile novamente e grave o firmware normal.
7. Remova os jumpers de loopback antes de conectar o DUT.

> **Observação sobre o código-fonte:** O texto gerado atualmente por `calibPoli.m` imprime um comentário que orienta inserir a estrutura antes de `polyCalibGain()` em `Analisis.cpp`. Na organização fornecida do projeto, o objeto de coeficientes ativo está definido em `Constants.h`; substitua essa definição existente, em vez de manter definições duplicadas nos dois arquivos.

## Interface BLE

O dispositivo anuncia-se com o nome:

```text
Gain_Analizer
```

O firmware implementa um serviço BLE GATT semelhante a uma UART, usando os seguintes UUIDs:

| Atributo GATT | UUID | Direção |
|---|---|---|
| Serviço UART | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` | — |
| Característica RX | `6E400002-B5A3-F393-E0A9-E50E24DCCA9E` | O cliente envia comandos ao analisador |
| Característica TX | `6E400003-B5A3-F393-E0A9-E50E24DCCA9E` | O analisador envia notificações ao cliente |

Utilize um aplicativo genérico de terminal BLE UART/GATT que permita escrever na característica RX e assinar as notificações da característica TX. O projeto atual não inclui um aplicativo dedicado para desktop ou dispositivo móvel.

### Comandos

Os comandos são enviados como texto pela característica RX. A maioria dos prefixos aceita variantes em letras minúsculas; para um comportamento previsível, utilize as formas em maiúsculas mostradas abaixo, especialmente `ON`.

| Comando | Argumento | Função |
|---|---|---|
| `Fi` | Frequência em Hz | Define o primeiro limite de frequência. |
| `Ff` | Frequência em Hz | Define o segundo limite de frequência. |
| `A` | `0` a `1` | Define a amplitude normalizada do sinal de teste. Valores fora dessa faixa não são aplicados. |
| `S` | Seletor de taxa de amostragem | Seleciona explicitamente uma taxa de amostragem. |
| `GE` | — | Seleciona o modo de ganho estéreo. |
| `GL` | — | Seleciona o modo de ganho do canal esquerdo. |
| `GR` | — | Seleciona o modo de ganho do canal direito. |
| `GC` | — | Seleciona o modo de calibração interna. |
| `LL` | — | Seleciona o modo de diafonia da esquerda para a direita. |
| `LR` | — | Seleciona o modo de diafonia da direita para a esquerda. |
| `ON` | — | Inicia a medição selecionada. |

Para o comando `S`, o firmware mapeia os seletores inteiros da seguinte forma:

| Comando | Taxa de amostragem selecionada |
|---|---:|
| `S8` | 8 kHz |
| `S16` | 16 kHz |
| `S32` | 32 kHz |
| `S44` | 44,1 kHz |
| `S48` | 48 kHz |
| `S88` | 88,2 kHz |
| `S96` | 96 kHz |

Exemplo de sequência para uma varredura estéreo de 100 Hz a 20 kHz, com amplitude normalizada de 0,5:

```text
Fi 100
Ff 20000
A 0.5
GE
ON
```

Para uma medição em frequência única, defina `Fi` como a frequência desejada e `Ff` com o mesmo valor, ou defina `Ff` como zero. Nesse caso, o sinal gerado será um tom único, em vez de uma varredura multissenoidal.

### Notificações de medição

Após uma medição, o analisador envia notificações contendo:

1. A frequência associada à maior magnitude de ganho calculada para cada canal.
2. Os valores de ganho RMS dos canais esquerdo e direito.
3. Uma tabela de frequência com os seguintes campos:

```text
Freq, L_mag, L_phs, R_mag, R_phs
```

As magnitudes e os valores RMS são expressos em dB; as fases são expressas em graus. Valores de magnitude indefinidos ou infinitos podem ser impressos como `-------`, `+Inf` ou `-Inf`.

## Configuração do firmware e atribuição dos pinos

As atribuições atuais de GPIO estão definidas em `Constants.h`:

| Sinal | GPIO |
|---|---:|
| Seleção A do multiplexador | 4 |
| Seleção B do multiplexador | 3 |
| BCLK do I²S | 6 |
| LRCLK do I²S (`LCR_PIN`) | 21 |
| Saída de dados I²S (`DOUT_PIN`) | 7 |
| Entrada de dados I²S (`DIN_PIN`) | 1 |
| MCLK do I²S | 0 |
| Controle de mute do DAC | 10 |
| Controle de filtro (`FLT_PIN`) | 20 |

Essas são as atribuições do firmware fornecido; isso não garante que todas as variantes da placa ESP32-C3 Super Mini exponham esses pinos da mesma forma. Confira o pinout da placa utilizada antes de fazer a fiação ou alterar a PCB.

## Arquivos do projeto

| Arquivo | Responsabilidade |
|---|---|
| `main.ino` | Inicializa o hardware e o servidor BLE, executa a tarefa principal, inicia as medições e formata a saída. |
| `BLE_IO.h` / `BLE_IO.cpp` | Serviço BLE GATT UART, interpretação dos comandos e transmissão de notificações. |
| `PCM.h` / `PCM.cpp` | Configuração I²S, geração do sinal de teste, aquisição de áudio e seleção dos modos do multiplexador analógico. |
| `Analisis.h` / `Analisis.cpp` | Processamento FFT, cálculos de ganho/fase/RMS e correção de calibração. |
| `MUX_in.h` / `MUX_in.cpp` | Controle do multiplexador analógico. |
| `Constants.h` | Parâmetros da FFT, atribuições GPIO, opções de depuração/calibração e coeficientes polinomiais. |
| `calibPoli.m` | Ajuste polinomial offline a partir de `medidas.txt`, usando GNU Octave ou MATLAB. |
| Esquemático KiCad | Referência do hardware analógico e digital. |

## Compilação e gravação

Os arquivos fornecidos não incluem um manifesto de compilação com versões fixadas nem versões exatas das dependências. O firmware utiliza:

- Um ambiente Arduino para ESP32-C3, com um core que forneça `ESP_I2S.h` e a integração FreeRTOS do ESP32.
- Uma implementação BLE compatível que forneça `NimBLEDevice.h`.
- A biblioteca Arduino KISS FFT ou um pacote compatível que forneça `KISS_FFT_Arduino.h`.

Procedimento geral:

1. Instale a Arduino IDE e o pacote de suporte a placas ESP32 da Espressif.
2. Instale ou habilite bibliotecas compatíveis com os headers listados acima.
3. Mantenha os arquivos `.ino`, `.cpp` e `.h` juntos no diretório do sketch, preservando os nomes usados nos includes (por exemplo, `Analisis.h` e `Constants.h`).
4. Selecione uma definição de placa ESP32-C3 compatível com o hardware ESP32-C3 Super Mini.
5. Selecione a porta serial correta, compile e grave o firmware.
6. O firmware inicializa a interface serial em **115200 baud**. A compilação normal habilita a saída de depuração serial por meio de `DEBUG_ON` em `Constants.h`.

As versões exatas do pacote de placas e das bibliotecas devem ser fixadas no repositório quando houver uma configuração de compilação verificada e reproduzível.

## Limitações e considerações atuais

- Os arquivos do projeto não definem uma especificação numérica completa para tensão máxima de entrada, tensão de saída, impedância de entrada ou exatidão da medição. Esses valores devem ser documentados a partir do projeto de hardware finalizado antes de o analisador ser usado como instrumento de referência.
- O atenuador de entrada deve ser recalibrado após cada ajuste físico. A calibração não torna seguro para o ADC um sinal eletricamente incompatível.
- O modelo polinomial é específico do analisador montado. Faça uma nova calibração após alterações relevantes no hardware, incluindo substituição de componentes ou mudanças no caminho analógico do sinal.
- A calibração polinomial utiliza dados de magnitude para modelar a resposta de ganho. A calibração operacional também registra a resposta de fase interna; o cálculo estéreo subtrai essa correção de fase. Atualmente, os cálculos em modo mono informam a diferença de fase direta entre os canais medido e de referência.
- O projeto atual não inclui um aplicativo gráfico dedicado; a interação é feita por meio de um terminal BLE GATT UART compatível.
- O código fornecido não inclui um arquivo de travamento de dependências (*dependency lockfile*) nem uma configuração de toolchain com versões fixadas.

## Licença

Nenhum arquivo de licença foi incluído nos arquivos fornecidos do projeto. Adicione um arquivo `LICENSE` antes de distribuir o repositório ou conceder permissões de reutilização.

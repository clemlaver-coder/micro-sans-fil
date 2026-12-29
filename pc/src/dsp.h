// Chaîne de traitement audio : filtre anti-bruit → volume → limiteur doux → vu-mètre.
// Code pur (aucune dépendance Windows), identique en logique à la version Android.
#pragma once

#include <cmath>

struct AudioProcessor {
  static constexpr int RATE = 48000;
  static constexpr int FRAMES = 960; // 20 ms par bloc

  // Seuils du filtre anti-bruit, mesurés avant le filtre (en dBFS).
  static constexpr double GATE_OPEN_DB = -42.0;
  static constexpr double GATE_CLOSE_DB = -50.0;
  static constexpr unsigned long long GATE_HOLD_MS = 180ULL;

  // Plage du vu-mètre, mesuré après le volume (ce qui part vers l'enceinte).
  static constexpr double METER_FLOOR_DB = -50.0;
  static constexpr double METER_CEIL_DB = -3.0;

  // Réglages (recopiés depuis l'interface avant chaque bloc).
  double volume = 1.0; // 1 = 100 %, jusqu'à ~1,77 à 150 %
  bool gateEnabled = true;
  bool outputOpen = true;

  // État interne.
  bool gateOpen = false;
  double gateGain = 0.0;
  double outGain = 1.0;
  double smoothed = 0.0;
  unsigned long long gateHoldUntil = 0;
  int frame = 0;

  void reset() {
    gateOpen = false;
    gateGain = 0.0;
    outGain = 1.0;
    smoothed = 0.0;
    gateHoldUntil = 0;
    frame = 0;
  }

  // Traite un bloc de n échantillons mono 16 bits.
  // Retourne true quand une nouvelle valeur de vu-mètre doit être publiée.
  bool process(const short* input, short* output, int n, unsigned long long nowMs,
               float* meterOut) {
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
      double value = input[i] / 32768.0;
      sum += value * value;
    }
    double inRms = std::sqrt(sum / n);

    // Filtre anti-bruit : le niveau est mesuré avant le filtre pour pouvoir le rouvrir.
    if (gateEnabled) {
      double db = 20.0 * std::log10(inRms + 1e-8);
      if (db > GATE_OPEN_DB) {
        gateOpen = true;
        gateHoldUntil = 0;
      } else if (gateOpen) {
        if (db < GATE_CLOSE_DB) {
          if (gateHoldUntil == 0) gateHoldUntil = nowMs + GATE_HOLD_MS;
          if (nowMs >= gateHoldUntil) {
            gateOpen = false;
            gateHoldUntil = 0;
          }
        } else {
          gateHoldUntil = 0;
        }
      }
    } else {
      gateOpen = true;
    }

    double gateTarget = gateOpen ? 1.0 : 0.0;
    gateGain += (gateTarget - gateGain) * (gateTarget > gateGain ? 0.35 : 0.12);
    double outTarget = outputOpen ? 1.0 : 0.0;
    outGain += (outTarget - outGain) * 0.25;

    double gain = gateGain * outGain * volume;
    double outSum = 0.0;
    for (int i = 0; i < n; i++) {
      double value = (input[i] / 32768.0) * gain;
      // Limiteur doux au-delà de 0,8 pour éviter la saturation.
      if (value > 0.8) {
        value = 0.8 + 0.2 * std::tanh((value - 0.8) / 0.2);
      } else if (value < -0.8) {
        value = -0.8 + 0.2 * std::tanh((value + 0.8) / 0.2);
      }
      outSum += value * value;
      if (output) output[i] = static_cast<short>(std::lround(value * 32767.0));
    }

    double outDb = 20.0 * std::log10(std::sqrt(outSum / n) + 1e-8);
    double raw = (outDb - METER_FLOOR_DB) / (METER_CEIL_DB - METER_FLOOR_DB);
    if (raw < 0.0) raw = 0.0;
    if (raw > 1.0) raw = 1.0;
    smoothed = raw >= smoothed ? raw : smoothed * 0.88 + raw * 0.12;
    if (smoothed < 0.004) smoothed = 0.0;

    if ((frame++ & 1) == 0) {
      if (meterOut) *meterOut = static_cast<float>(smoothed);
      return true;
    }
    return false;
  }
};

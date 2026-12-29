// Chaîne de traitement audio : filtre passe-haut/bas → filtre anti-bruit → volume →
// limiteur doux → vu-mètre. Code pur (aucune dépendance Windows).
#pragma once

#include <cmath>

// Filtre biquad (formules RBJ), en précision double.
struct Biquad {
  double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
  double z1 = 0.0, z2 = 0.0;

  void reset() {
    z1 = 0.0;
    z2 = 0.0;
  }

  void setHighpass(double rate, double freq, double q) {
    const double w0 = 2.0 * 3.14159265358979323846 * freq / rate;
    const double cw = std::cos(w0);
    const double sw = std::sin(w0);
    const double alpha = sw / (2.0 * q);
    const double a0 = 1.0 + alpha;
    b0 = (1.0 + cw) * 0.5 / a0;
    b1 = -(1.0 + cw) / a0;
    b2 = b0;
    a1 = -2.0 * cw / a0;
    a2 = (1.0 - alpha) / a0;
  }

  void setLowpass(double rate, double freq, double q) {
    const double w0 = 2.0 * 3.14159265358979323846 * freq / rate;
    const double cw = std::cos(w0);
    const double sw = std::sin(w0);
    const double alpha = sw / (2.0 * q);
    const double a0 = 1.0 + alpha;
    b0 = (1.0 - cw) * 0.5 / a0;
    b1 = (1.0 - cw) / a0;
    b2 = b0;
    a1 = -2.0 * cw / a0;
    a2 = (1.0 - alpha) / a0;
  }

  inline double process(double x) {
    const double y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
  }
};

struct AudioProcessor {
  static constexpr int RATE = 48000;
  static constexpr int FRAMES = 960; // 20 ms par bloc

  // Bande passante de la voix : coupe le grondement grave et le souffle aigu.
  static constexpr double HIGHPASS_HZ = 120.0;
  static constexpr double LOWPASS_HZ = 7000.0;

  // Filtre anti-bruit : seuil d'ouverture réglable (dBFS), fermeture 8 dB plus bas.
  static constexpr double GATE_CLOSE_OFFSET_DB = 8.0;
  static constexpr double DEFAULT_GATE_DB = -38.0;
  static constexpr unsigned long long GATE_HOLD_MS = 180ULL;
  // Mesure du bruit ambiant : 2 secondes.
  static constexpr long long CALIBRATION_SAMPLES = static_cast<long long>(RATE) * 2;

  // Plage du vu-mètre, mesuré après le volume (ce qui part vers l'enceinte).
  static constexpr double METER_FLOOR_DB = -50.0;
  static constexpr double METER_CEIL_DB = -3.0;

  // Réglages (recopiés depuis l'interface avant chaque bloc).
  double volume = 1.0; // 1 = 100 %, jusqu'à ~1,77 à 150 %
  bool gateEnabled = true;
  bool outputOpen = true;
  double gateThresholdDb = DEFAULT_GATE_DB;
  bool calibrating = false;

  // État interne.
  bool gateOpen = false;
  double gateGain = 0.0;
  double outGain = 1.0;
  double smoothed = 0.0;
  unsigned long long gateHoldUntil = 0;
  int frame = 0;
  bool filtersReady = false;
  Biquad highpass;
  Biquad lowpass;
  double calibPower = 0.0;
  long long calibSamples = 0;
  double calibDb = -90.0;

  AudioProcessor() {
    reset();
  }

  void reset() {
    if (!filtersReady) {
      highpass.setHighpass(RATE, HIGHPASS_HZ, 0.7071);
      lowpass.setLowpass(RATE, LOWPASS_HZ, 0.7071);
      filtersReady = true;
    }
    highpass.reset();
    lowpass.reset();
    gateOpen = false;
    gateGain = 0.0;
    outGain = 1.0;
    smoothed = 0.0;
    gateHoldUntil = 0;
    frame = 0;
    calibrating = false;
    calibPower = 0.0;
    calibSamples = 0;
    calibDb = -90.0;
  }

  // Traite un bloc de n échantillons mono 16 bits.
  // Retourne true quand une nouvelle valeur de vu-mètre doit être publiée.
  bool process(const short* input, short* output, int n, unsigned long long nowMs,
               float* meterOut) {
    if (n > FRAMES) n = FRAMES;
    double filtered[FRAMES];
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
      double x = input[i] / 32768.0;
      x = highpass.process(x);
      x = lowpass.process(x);
      filtered[i] = x;
      sum += x * x;
    }
    const double inRms = std::sqrt(sum / n);

    // Mesure du bruit ambiant : la sortie reste muette, on mesure seulement le micro.
    if (calibrating) {
      calibPower += sum;
      calibSamples += n;
      if (output) {
        for (int i = 0; i < n; i++) output[i] = 0;
      }
      gateOpen = false;
      gateGain = 0.0;
      outGain = 0.0;
      smoothed = 0.0;
      gateHoldUntil = 0;
      if (calibSamples >= CALIBRATION_SAMPLES) {
        calibDb = 10.0 * std::log10(calibPower / static_cast<double>(calibSamples) + 1e-12);
        calibrating = false;
      }
      if (meterOut) *meterOut = 0.0f;
      return true;
    }

    const double inDb = 20.0 * std::log10(inRms + 1e-8);
    const double openDb = gateThresholdDb;
    const double closeDb = openDb - GATE_CLOSE_OFFSET_DB;

    // Filtre anti-bruit : le niveau est mesuré avant le filtre pour pouvoir le rouvrir.
    if (gateEnabled) {
      if (inDb > openDb) {
        gateOpen = true;
        gateHoldUntil = 0;
      } else if (gateOpen) {
        if (inDb < closeDb) {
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

    // Atténuation progressive autour du seuil : le bruit résiduel est réduit,
    // et la parole (au-dessus du seuil) passe à plein volume.
    double target;
    if (!gateEnabled) {
      target = 1.0;
    } else if (gateOpen) {
      double t = (inDb - closeDb) / (openDb + 3.0 - closeDb);
      if (t < 0.0) t = 0.0;
      if (t > 1.0) t = 1.0;
      target = 0.25 + 0.75 * t;
    } else {
      target = 0.0;
    }
    gateGain += (target - gateGain) * (target > gateGain ? 0.35 : 0.12);
    double outTarget = outputOpen ? 1.0 : 0.0;
    outGain += (outTarget - outGain) * 0.25;

    double gain = gateGain * outGain * volume;
    double outSum = 0.0;
    for (int i = 0; i < n; i++) {
      double value = filtered[i] * gain;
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

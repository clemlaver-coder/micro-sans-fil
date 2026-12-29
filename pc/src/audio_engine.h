// Moteur audio Windows : micro (waveIn) → traitement → sortie par défaut (waveOut).
// La sortie par défaut de Windows est celle de l'enceinte branchée en jack (ou du casque).
#pragma once

#include <windows.h>

#include <atomic>
#include <string>

#include "dsp.h"

class AudioEngine {
 public:
  using MeterFn = void (*)(void* ctx, float level);
  using ErrorFn = void (*)(void* ctx);

  AudioEngine();
  ~AudioEngine();
  AudioEngine(const AudioEngine&) = delete;
  AudioEngine& operator=(const AudioEngine&) = delete;

  void setListener(void* ctx, MeterFn onMeter, ErrorFn onError);
  void setVolume(float value);
  void setGate(bool enabled);
  void setGateThresholdDb(double db);
  void setOutputOpen(bool open);

  // Mesure du bruit ambiant (2 s, sortie muette). Le résultat se récupère avec
  // takeCalibrationDb() une fois isCalibrating() revenu à false.
  void beginCalibrate();
  bool isCalibrating() const { return calibrating_.load(); }
  bool takeCalibrationDb(double* dbOut);

  // Ouvre le micro et la sortie, puis démarre le traitement.
  // Les erreurs d'ouverture sont signalées par le rappel onError.
  bool start(std::wstring* error);
  void stop();
  bool isRunning() const { return running_.load(); }
  std::wstring lastError();

 private:
  static DWORD WINAPI threadProc(LPVOID self);
  void run();
  void setError(const std::wstring& text);

  void* ctx_ = nullptr;
  MeterFn onMeter_ = nullptr;
  ErrorFn onError_ = nullptr;

  std::atomic<float> volume_{1.0f};
  std::atomic<bool> gate_{true};
  std::atomic<double> gateDb_{AudioProcessor::DEFAULT_GATE_DB};
  std::atomic<bool> outputOpen_{true};
  std::atomic<bool> running_{false};
  std::atomic<bool> stopRequested_{false};
  std::atomic<bool> calibrateRequested_{false};
  std::atomic<bool> calibrating_{false};
  std::atomic<double> calibResultDb_{0.0};
  std::atomic<bool> calibResultReady_{false};

  CRITICAL_SECTION lock_{};
  std::wstring error_;
  HANDLE thread_ = nullptr;
  AudioProcessor processor_;
};

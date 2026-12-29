#include "audio_engine.h"

#include <mmsystem.h>

#include <cstring>

namespace {

constexpr int kRate = AudioProcessor::RATE;
constexpr int kFrames = AudioProcessor::FRAMES;
constexpr int kBuffers = 6; // 6 blocs de 20 ms = 120 ms de marge

std::wstring openFailMessage(MMRESULT r, bool input) {
  if (input) {
    switch (r) {
      case MMSYSERR_NODRIVER:
      case MMSYSERR_BADDEVICEID:
        return L"Aucun micro détecté sur cet ordinateur.";
      case WAVERR_BADFORMAT:
        return L"Le micro de cet ordinateur n'accepte pas le format audio nécessaire.";
      default:
        return L"Impossible d'ouvrir le micro. Vérifiez qu'une autre application ne l'utilise"
               L" pas et que l'accès au micro est autorisé dans les paramètres Windows"
               L" (Confidentialité et sécurité → Micro).";
    }
  }
  switch (r) {
    case MMSYSERR_NODRIVER:
    case MMSYSERR_BADDEVICEID:
      return L"Aucune sortie audio détectée. Branchez votre enceinte ou votre casque, puis"
             L" réessayez.";
    case WAVERR_BADFORMAT:
      return L"La sortie audio de cet ordinateur n'accepte pas le format audio nécessaire.";
    default:
      return L"Impossible d'ouvrir la sortie audio. Vérifiez qu'une enceinte ou un casque est"
             L" bien branché, puis réessayez.";
  }
}

} // namespace

AudioEngine::AudioEngine() {
  InitializeCriticalSection(&lock_);
}

AudioEngine::~AudioEngine() {
  stop();
  DeleteCriticalSection(&lock_);
}

void AudioEngine::setListener(void* ctx, MeterFn onMeter, ErrorFn onError) {
  ctx_ = ctx;
  onMeter_ = onMeter;
  onError_ = onError;
}

void AudioEngine::setVolume(float value) {
  volume_.store(value);
}

void AudioEngine::setGate(bool enabled) {
  gate_.store(enabled);
}

void AudioEngine::setGateThresholdDb(double db) {
  gateDb_.store(db);
}

void AudioEngine::beginCalibrate() {
  calibResultReady_.store(false);
  calibrateRequested_.store(true);
}

bool AudioEngine::takeCalibrationDb(double* dbOut) {
  if (!calibResultReady_.exchange(false)) return false;
  if (dbOut) *dbOut = calibResultDb_.load();
  return true;
}

void AudioEngine::setOutputOpen(bool open) {
  outputOpen_.store(open);
}

void AudioEngine::setError(const std::wstring& text) {
  EnterCriticalSection(&lock_);
  error_ = text;
  LeaveCriticalSection(&lock_);
}

std::wstring AudioEngine::lastError() {
  EnterCriticalSection(&lock_);
  std::wstring copy = error_;
  LeaveCriticalSection(&lock_);
  return copy;
}

bool AudioEngine::start(std::wstring* error) {
  if (running_.load()) return true;
  stopRequested_.store(false);
  calibrateRequested_.store(false);
  calibrating_.store(false);
  calibResultReady_.store(false);
  setError(L"");
  running_.store(true);
  thread_ = CreateThread(nullptr, 0, &AudioEngine::threadProc, this, 0, nullptr);
  if (!thread_) {
    running_.store(false);
    if (error) *error = L"Impossible de démarrer le moteur audio.";
    return false;
  }
  return true;
}

void AudioEngine::stop() {
  stopRequested_.store(true);
  calibrateRequested_.store(false);
  calibrating_.store(false);
  HANDLE t = thread_;
  if (t) {
    WaitForSingleObject(t, 3000);
    CloseHandle(t);
    thread_ = nullptr;
  }
  running_.store(false);
}

DWORD WINAPI AudioEngine::threadProc(LPVOID self) {
  static_cast<AudioEngine*>(self)->run();
  return 0;
}

void AudioEngine::run() {
  WAVEFORMATEX fmt{};
  fmt.wFormatTag = WAVE_FORMAT_PCM;
  fmt.nChannels = 1;
  fmt.nSamplesPerSec = kRate;
  fmt.wBitsPerSample = 16;
  fmt.nBlockAlign = 2;
  fmt.nAvgBytesPerSec = kRate * 2;

  HWAVEIN hwi = nullptr;
  HWAVEOUT hwo = nullptr;
  bool timerRaised = false;

  auto finish = [&](const std::wstring& error) {
    if (hwi) {
      waveInStop(hwi);
      waveInReset(hwi);
    }
    if (hwo) waveOutReset(hwo);
    if (timerRaised) timeEndPeriod(1);
    if (hwi) waveInClose(hwi);
    if (hwo) waveOutClose(hwo);
    running_.store(false);
    if (!error.empty()) {
      setError(error);
      if (onError_) onError_(ctx_);
    }
  };

  MMRESULT r = waveInOpen(&hwi, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL);
  if (r != MMSYSERR_NOERROR) {
    hwi = nullptr;
    finish(openFailMessage(r, true));
    return;
  }
  r = waveOutOpen(&hwo, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL);
  if (r != MMSYSERR_NOERROR) {
    hwo = nullptr;
    finish(openFailMessage(r, false));
    return;
  }
  timeBeginPeriod(1);
  timerRaised = true;

  WAVEHDR inHdr[kBuffers]{};
  WAVEHDR outHdr[kBuffers]{};
  short inBuf[kBuffers][kFrames];
  short outBuf[kBuffers][kFrames];
  bool outPrepared[kBuffers]{};
  bool outUsed[kBuffers]{};
  short processed[kFrames];

  std::wstring error;

  auto releaseHeaders = [&]() {
    for (int i = 0; i < kBuffers; i++) {
      if (inHdr[i].dwFlags & WHDR_PREPARED) {
        waveInUnprepareHeader(hwi, &inHdr[i], sizeof(WAVEHDR));
      }
    }
    for (int i = 0; i < kBuffers; i++) {
      if (outPrepared[i] && (outHdr[i].dwFlags & WHDR_PREPARED)) {
        waveOutUnprepareHeader(hwo, &outHdr[i], sizeof(WAVEHDR));
      }
    }
  };

  for (int i = 0; i < kBuffers && error.empty(); i++) {
    inHdr[i].lpData = reinterpret_cast<LPSTR>(inBuf[i]);
    inHdr[i].dwBufferLength = kFrames * 2;
    if (waveInPrepareHeader(hwi, &inHdr[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
      error = L"Impossible de préparer l'entrée du micro. Réessayez.";
      break;
    }
    if (waveInAddBuffer(hwi, &inHdr[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
      error = L"Impossible de démarrer le micro. Réessayez.";
      break;
    }
  }
  if (error.empty() && waveInStart(hwi) != MMSYSERR_NOERROR) {
    error = L"Le micro n'a pas pu démarrer. Réessayez.";
  }

  processor_.reset();
  processor_.volume = volume_.load();
  processor_.gateEnabled = gate_.load();
  processor_.outputOpen = outputOpen_.load();
  processor_.gateThresholdDb = gateDb_.load();
  // Démarre directement dans le bon état : rien ne sort avant l'appui en mode « appuyer pour parler ».
  if (!processor_.gateEnabled) processor_.gateGain = 1.0;
  if (!processor_.outputOpen) processor_.outGain = 0.0;
  const ULONGLONG startTick = GetTickCount64();

  while (error.empty() && !stopRequested_.load()) {
    if (calibrateRequested_.exchange(false)) {
      processor_.calibrating = true;
      processor_.calibPower = 0.0;
      processor_.calibSamples = 0;
      calibrating_.store(true);
    }
    bool didWork = false;
    for (int i = 0; i < kBuffers && error.empty(); i++) {
      if (!(inHdr[i].dwFlags & WHDR_DONE)) continue;
      didWork = true;

      int n = static_cast<int>(inHdr[i].dwBytesRecorded / 2);
      if (n > kFrames) n = kFrames;

      if (n > 0) {
        processor_.volume = volume_.load();
        processor_.gateEnabled = gate_.load();
        processor_.outputOpen = outputOpen_.load();
        processor_.gateThresholdDb = gateDb_.load();
        float meter = 0.0f;
        bool publish = processor_.process(inBuf[i], processed, n,
                                          static_cast<unsigned long long>(GetTickCount64() - startTick),
                                          &meter);
        if (publish && onMeter_) onMeter_(ctx_, meter);
        if (calibrating_.load() && !processor_.calibrating) {
          calibrating_.store(false);
          calibResultDb_.store(processor_.calibDb);
          calibResultReady_.store(true);
        }

        // Copie vers un tampon de sortie libre.
        int slot = -1;
        for (int j = 0; j < kBuffers; j++) {
          if (!outUsed[j] || (outHdr[j].dwFlags & WHDR_DONE)) {
            slot = j;
            break;
          }
        }
        if (slot >= 0) {
          if (!outPrepared[slot]) {
            outHdr[slot].lpData = reinterpret_cast<LPSTR>(outBuf[slot]);
            outHdr[slot].dwBufferLength = kFrames * 2;
            if (waveOutPrepareHeader(hwo, &outHdr[slot], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
              error = L"Impossible de préparer la sortie audio. Réessayez.";
            } else {
              outPrepared[slot] = true;
            }
          }
          if (error.empty()) {
            std::memcpy(outBuf[slot], processed, static_cast<size_t>(n) * sizeof(short));
            outHdr[slot].dwBufferLength = static_cast<DWORD>(n * 2);
            outHdr[slot].dwFlags &= ~WHDR_DONE;
            if (waveOutWrite(hwo, &outHdr[slot], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
              error = L"La sortie audio ne répond plus. Rebranchez l'enceinte, puis réactivez le"
                      L" micro.";
            } else {
              outUsed[slot] = true;
            }
          }
        }
      }

      // Remet le tampon d'entrée dans la file d'attente du micro.
      inHdr[i].dwFlags &= ~WHDR_DONE;
      inHdr[i].dwBytesRecorded = 0;
      if (waveInAddBuffer(hwi, &inHdr[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR && error.empty()) {
        error = L"Le micro ne répond plus. Débranchez-le et rebranchez-le, puis réactivez le"
                L" micro.";
      }
    }
    if (!didWork) Sleep(1);
  }

  if (hwi) {
    waveInStop(hwi);
    waveInReset(hwi);
  }
  if (hwo) waveOutReset(hwo);
  releaseHeaders();
  finish(error);
}

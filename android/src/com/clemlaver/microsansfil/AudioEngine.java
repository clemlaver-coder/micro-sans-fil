package com.clemlaver.microsansfil;

import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioRecord;
import android.media.AudioTrack;
import android.media.MediaRecorder;

/**
 * Chaîne audio native : micro (AudioRecord) → filtre anti-bruit → volume → sortie média (AudioTrack).
 * La sortie utilise USAGE_MEDIA en mode normal : Android l'envoie donc vers l'enceinte Bluetooth
 * connectée (A2DP) quand il y en a une, sinon vers le haut-parleur du téléphone.
 */
public final class AudioEngine {
  public interface Listener {
    void onMeter(float level);

    void onError(String message);
  }

  private static final int SAMPLE_RATE = 48000;
  private static final int FRAMES = 960; // 20 ms par bloc

  // Seuils du filtre anti-bruit, mesurés avant le filtre (en dBFS).
  private static final double GATE_OPEN_DB = -42.0;
  private static final double GATE_CLOSE_DB = -50.0;
  private static final long GATE_HOLD_MS = 180L;

  // Plage du vu-mètre, mesuré après le volume (ce qui part vers l'enceinte).
  private static final float METER_FLOOR_DB = -50f;
  private static final float METER_CEIL_DB = -3f;

  private final Listener listener;

  private volatile boolean running;
  private Thread thread;
  private AudioRecord record;
  private AudioTrack track;

  private volatile float volume = 1f;
  private volatile boolean gateEnabled = true;
  private volatile boolean outputOpen = true;

  public AudioEngine(Listener listener) {
    this.listener = listener;
  }

  /** Volume linéaire : 1 = 100 %, jusqu'à environ 1,77 à 150 %. */
  public void setVolume(float value) {
    volume = value;
  }

  public void setGate(boolean enabled) {
    gateEnabled = enabled;
  }

  /** Faux = silencieux (mode muet ou « appuyer pour parler » relâché). */
  public void setOutputOpen(boolean open) {
    outputOpen = open;
  }

  public void start() throws Exception {
    int minRecord =
        AudioRecord.getMinBufferSize(
            SAMPLE_RATE, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT);
    if (minRecord <= 0) {
      throw new IllegalStateException("Le micro de cet appareil n'est pas compatible.");
    }
    int recordBuffer = Math.max(minRecord, FRAMES * 2 * 4);
    AudioRecord rec =
        new AudioRecord(
            MediaRecorder.AudioSource.MIC,
            SAMPLE_RATE,
            AudioFormat.CHANNEL_IN_MONO,
            AudioFormat.ENCODING_PCM_16BIT,
            recordBuffer);
    if (rec.getState() != AudioRecord.STATE_INITIALIZED) {
      rec.release();
      throw new IllegalStateException(
          "Impossible d'ouvrir le micro (déjà utilisé par une autre application ?).");
    }

    int minOutput =
        AudioTrack.getMinBufferSize(
            SAMPLE_RATE, AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT);
    int outputBuffer = Math.max(minOutput, FRAMES * 2 * 4);
    AudioTrack trk =
        new AudioTrack.Builder()
            .setAudioAttributes(
                new AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_MEDIA)
                    .setContentType(AudioAttributes.CONTENT_TYPE_SPEECH)
                    .build())
            .setAudioFormat(
                new AudioFormat.Builder()
                    .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                    .setSampleRate(SAMPLE_RATE)
                    .setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
                    .build())
            .setBufferSizeInBytes(outputBuffer)
            .setTransferMode(AudioTrack.MODE_STREAM)
            .build();
    if (trk.getState() != AudioTrack.STATE_INITIALIZED) {
      trk.release();
      rec.release();
      throw new IllegalStateException("Impossible d'ouvrir la sortie audio.");
    }

    try {
      rec.startRecording();
      if (rec.getRecordingState() != AudioRecord.RECORDSTATE_RECORDING) {
        throw new IllegalStateException("Le micro n'a pas pu démarrer.");
      }
      trk.play();
    } catch (Exception e) {
      release(rec, trk);
      throw e;
    }

    record = rec;
    track = trk;
    running = true;
    thread = new Thread(this::pump, "micro-audio");
    thread.start();
  }

  public void stop() {
    running = false;
    Thread t = thread;
    thread = null;
    if (t != null) {
      try {
        t.join(600);
      } catch (InterruptedException ignored) {
        Thread.currentThread().interrupt();
      }
    }
    release(record, track);
    record = null;
    track = null;
  }

  private void pump() {
    short[] input = new short[FRAMES];
    short[] output = new short[FRAMES];

    boolean gateOpen = !gateEnabled;
    double gateGain = gateEnabled ? 0.0 : 1.0;
    double outGain = outputOpen ? 1.0 : 0.0;
    long gateHoldUntil = 0L;
    float smoothed = 0f;
    int frame = 0;
    int readErrors = 0;

    try {
      while (running) {
        int n = record.read(input, 0, FRAMES);
        if (n <= 0) {
          if (n == AudioRecord.ERROR_INVALID_OPERATION || n == AudioRecord.ERROR_BAD_VALUE) {
            throw new IllegalStateException("Lecture du micro impossible.");
          }
          readErrors++;
          if (readErrors > 25) throw new IllegalStateException("Le micro ne répond plus.");
          continue;
        }
        readErrors = 0;

        double sum = 0.0;
        for (int i = 0; i < n; i++) {
          double value = input[i] / 32768.0;
          sum += value * value;
        }
        double inRms = Math.sqrt(sum / n);

        // Filtre anti-bruit : le niveau est mesuré avant le filtre pour pouvoir le rouvrir.
        if (gateEnabled) {
          double db = 20.0 * Math.log10(inRms + 1e-8);
          long now = System.currentTimeMillis();
          if (db > GATE_OPEN_DB) {
            gateOpen = true;
            gateHoldUntil = 0L;
          } else if (gateOpen) {
            if (db < GATE_CLOSE_DB) {
              if (gateHoldUntil == 0L) gateHoldUntil = now + GATE_HOLD_MS;
              if (now >= gateHoldUntil) {
                gateOpen = false;
                gateHoldUntil = 0L;
              }
            } else {
              gateHoldUntil = 0L;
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
            value = 0.8 + 0.2 * Math.tanh((value - 0.8) / 0.2);
          } else if (value < -0.8) {
            value = -0.8 + 0.2 * Math.tanh((value + 0.8) / 0.2);
          }
          outSum += value * value;
          output[i] = (short) Math.round(value * 32767.0);
        }

        int written = 0;
        while (running && written < n) {
          int w = track.write(output, written, n - written, AudioTrack.WRITE_BLOCKING);
          if (w < 0) {
            throw new IllegalStateException("Écriture audio impossible.");
          }
          written += w;
        }

        double outDb = 20.0 * Math.log10(Math.sqrt(outSum / n) + 1e-8);
        float raw =
            (float)
                Math.max(
                    0.0,
                    Math.min(
                        1.0, (outDb - METER_FLOOR_DB) / (METER_CEIL_DB - METER_FLOOR_DB)));
        smoothed = raw >= smoothed ? raw : smoothed * 0.88f + raw * 0.12f;
        if (smoothed < 0.004f) smoothed = 0f;
        if ((frame++ & 1) == 0) {
          listener.onMeter(smoothed);
        }
      }
    } catch (Throwable error) {
      if (running) {
        running = false;
        listener.onError(
            "Le micro s'est arrêté de façon inattendue. Appuyez de nouveau pour réessayer.");
      }
    }
  }

  private static void release(AudioRecord rec, AudioTrack trk) {
    if (rec != null) {
      try {
        if (rec.getRecordingState() == AudioRecord.RECORDSTATE_RECORDING) rec.stop();
      } catch (Throwable ignored) {
        // Rien à faire.
      }
      try {
        rec.release();
      } catch (Throwable ignored) {
        // Rien à faire.
      }
    }
    if (trk != null) {
      try {
        if (trk.getPlayState() != AudioTrack.PLAYSTATE_STOPPED) trk.stop();
      } catch (Throwable ignored) {
        // Rien à faire.
      }
      try {
        trk.release();
      } catch (Throwable ignored) {
        // Rien à faire.
      }
    }
  }
}

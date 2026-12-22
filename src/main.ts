import './style.css';

type Mode = 'open' | 'ptt';
type AppState = 'idle' | 'starting' | 'live' | 'muted' | 'armed' | 'talking';
type Tone = 'idle' | 'live' | 'warn' | 'accent';
type MessageKind = 'error' | 'info';

interface Settings {
  mode: Mode;
  volume: number;
  gate: boolean;
}

interface Engine {
  ctx: AudioContext;
  stream: MediaStream;
  source: MediaStreamAudioSourceNode;
  gateAnalyser: AnalyserNode;
  gateGain: GainNode;
  master: GainNode;
  meterAnalyser: AnalyserNode;
  gateBuffer: Float32Array<ArrayBuffer>;
  meterBuffer: Float32Array<ArrayBuffer>;
  raf: number;
}

class StartupError extends Error {
  constructor(public readonly code: 'insecure' | 'unsupported') {
    super(code);
    this.name = 'StartupError';
  }
}

const SETTINGS_KEY = 'micro-sans-fil:settings';
const DEFAULTS: Settings = { mode: 'open', volume: 100, gate: true };
const MAX_VOLUME = 150;

// Levels in dBFS measured before the gate (microphone input).
const GATE_OPEN_DB = -42;
const GATE_CLOSE_DB = -50;
const GATE_HOLD_MS = 180;

// Levels in dBFS measured after the volume stage (signal sent to the speaker).
const METER_FLOOR_DB = -50;
const METER_CEIL_DB = -3;

const ICON_MIC = `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><rect x="9" y="2.5" width="6" height="11.5" rx="3"/><path d="M5.5 11.5a6.5 6.5 0 0 0 13 0"/><path d="M12 18v3"/><path d="M8.5 21h7"/></svg>`;
const ICON_MIC_OFF = `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><rect x="9" y="2.5" width="6" height="11.5" rx="3"/><path d="M5.5 11.5a6.5 6.5 0 0 0 13 0"/><path d="M12 18v3"/><path d="M8.5 21h7"/><path d="M4 3l16 18"/></svg>`;

const el = {
  app: document.querySelector<HTMLDivElement>('#app')!,
  pill: document.querySelector<HTMLSpanElement>('#status-pill')!,
  setup: document.querySelector<HTMLElement>('#setup')!,
  vu: document.querySelector<HTMLDivElement>('#vu')!,
  vuFill: document.querySelector<HTMLDivElement>('#vu-fill')!,
  mainBtn: document.querySelector<HTMLButtonElement>('#main-btn')!,
  mainIcon: document.querySelector<HTMLSpanElement>('#main-icon')!,
  mainHint: document.querySelector<HTMLParagraphElement>('#main-hint')!,
  volume: document.querySelector<HTMLInputElement>('#volume')!,
  volumeOut: document.querySelector<HTMLOutputElement>('#volume-out')!,
  gate: document.querySelector<HTMLInputElement>('#gate')!,
  modeInputs: Array.from(document.querySelectorAll<HTMLInputElement>('input[name="mode"]')),
  stopBtn: document.querySelector<HTMLButtonElement>('#stop-btn')!,
  micName: document.querySelector<HTMLParagraphElement>('#mic-name')!,
  message: document.querySelector<HTMLParagraphElement>('#message')!,
};

let settings: Settings = { ...DEFAULTS };
let engine: Engine | null = null;
let starting = false;

// Open mode: muted toggles the output. Push-to-talk mode: talking is true while held.
let muted = false;
let talking = false;

// Noise gate runtime.
let gateOpen = false;
let gateHoldUntil = 0;

// Meter runtime.
let meterLevel = 0;

let wakeLock: WakeLockSentinel | null = null;

function clamp(value: number, min: number, max: number): number {
  return Math.min(max, Math.max(min, value));
}

function loadSettings(): Settings {
  try {
    const raw = localStorage.getItem(SETTINGS_KEY);
    if (!raw) return { ...DEFAULTS };
    const parsed = JSON.parse(raw) as Partial<Settings>;
    return {
      mode: parsed.mode === 'ptt' ? 'ptt' : 'open',
      volume: Number.isFinite(parsed.volume)
        ? clamp(Number(parsed.volume), 0, MAX_VOLUME)
        : DEFAULTS.volume,
      gate: typeof parsed.gate === 'boolean' ? parsed.gate : DEFAULTS.gate,
    };
  } catch {
    return { ...DEFAULTS };
  }
}

function saveSettings(): void {
  try {
    localStorage.setItem(SETTINGS_KEY, JSON.stringify(settings));
  } catch {
    // Private mode or full storage: settings simply are not remembered.
  }
}

/* ---------- UI helpers ---------- */

function setMessage(text: string, kind: MessageKind): void {
  el.message.textContent = text;
  el.message.dataset.kind = kind;
  el.message.hidden = false;
}

function clearMessage(): void {
  el.message.hidden = true;
  el.message.textContent = '';
}

function syncVolumeUi(): void {
  el.volumeOut.textContent = `${settings.volume} %`;
  el.volume.style.setProperty('--pct', `${(settings.volume / MAX_VOLUME) * 100}%`);
}

function resetMeter(): void {
  meterLevel = 0;
  el.vuFill.style.transform = 'scaleX(0)';
  el.vu.setAttribute('aria-valuenow', '0');
}

function currentState(): AppState {
  if (!engine) return starting ? 'starting' : 'idle';
  if (settings.mode === 'ptt') return talking ? 'talking' : 'armed';
  return muted ? 'muted' : 'live';
}

function render(): void {
  const state = currentState();
  el.app.dataset.state = state;
  el.app.dataset.mode = settings.mode;

  const pills: Record<AppState, { text: string; tone: Tone }> = {
    idle: { text: 'Micro coupé', tone: 'idle' },
    starting: { text: 'Démarrage…', tone: 'accent' },
    live: { text: 'En direct', tone: 'live' },
    muted: { text: 'Muet', tone: 'warn' },
    armed: { text: 'Prêt à parler', tone: 'accent' },
    talking: { text: 'En direct', tone: 'live' },
  };
  el.pill.textContent = pills[state].text;
  el.pill.dataset.tone = pills[state].tone;

  const hints: Record<AppState, string> = {
    idle: 'Appuyez pour activer le micro',
    starting: 'Démarrage du micro…',
    live: 'Micro ouvert — appuyez pour couper le son',
    muted: 'Micro coupé — appuyez pour rouvrir',
    armed: 'Maintenez appuyé pour parler',
    talking: 'Parlez ! Relâchez pour arrêter',
  };
  el.mainHint.textContent = hints[state];

  const labels: Record<AppState, string> = {
    idle: 'Activer le micro',
    starting: 'Démarrage du micro',
    live: 'Couper le son du micro',
    muted: 'Rouvrir le micro',
    armed: 'Maintenir pour parler',
    talking: 'Parler (relâchez pour arrêter)',
  };
  el.mainBtn.setAttribute('aria-label', labels[state]);
  if (engine && settings.mode === 'open') {
    el.mainBtn.setAttribute('aria-pressed', String(!muted));
  } else {
    el.mainBtn.removeAttribute('aria-pressed');
  }
  el.mainBtn.disabled = state === 'starting';

  el.mainIcon.innerHTML = state === 'muted' ? ICON_MIC_OFF : ICON_MIC;

  el.setup.hidden = engine !== null || starting;
  el.stopBtn.hidden = engine === null;
}

/* ---------- Gain ---------- */

function gainValue(): number {
  return Math.pow(settings.volume / 100, 1.4);
}

function targetGain(): number {
  if (!engine) return 0;
  if (settings.mode === 'ptt') return talking ? gainValue() : 0.0001;
  return muted ? 0.0001 : gainValue();
}

function applyGain(): void {
  const e = engine;
  if (!e) return;
  const now = e.ctx.currentTime;
  e.master.gain.cancelScheduledValues(now);
  e.master.gain.setTargetAtTime(targetGain(), now, 0.02);
}

function resumeIfNeeded(): void {
  if (engine && engine.ctx.state !== 'running') {
    void engine.ctx.resume().catch(() => undefined);
  }
}

/* ---------- Wake lock ---------- */

async function requestWakeLock(): Promise<void> {
  if (!('wakeLock' in navigator) || document.visibilityState !== 'visible') return;
  try {
    const lock = await navigator.wakeLock.request('screen');
    if (!engine) {
      void lock.release().catch(() => undefined);
      return;
    }
    wakeLock = lock;
    lock.addEventListener('release', () => {
      if (wakeLock === lock) wakeLock = null;
    });
  } catch {
    wakeLock = null;
  }
}

async function releaseWakeLock(): Promise<void> {
  const lock = wakeLock;
  wakeLock = null;
  if (lock) {
    try {
      await lock.release();
    } catch {
      // Already released.
    }
  }
}

/* ---------- Meter & gate loop ---------- */

function rms(buffer: Float32Array): number {
  let sum = 0;
  for (let i = 0; i < buffer.length; i++) {
    const value = buffer[i];
    sum += value * value;
  }
  return Math.sqrt(sum / buffer.length);
}

function toDb(value: number): number {
  return 20 * Math.log10(value + 1e-8);
}

function tick(): void {
  const e = engine;
  if (!e) return;

  const nowMs = performance.now();
  const nowSec = e.ctx.currentTime;

  // Noise gate: watch the microphone signal before the gate, so it can reopen.
  e.gateAnalyser.getFloatTimeDomainData(e.gateBuffer);
  const inputDb = toDb(rms(e.gateBuffer));

  if (settings.gate) {
    if (inputDb > GATE_OPEN_DB) {
      gateOpen = true;
      gateHoldUntil = 0;
    } else if (gateOpen) {
      if (inputDb < GATE_CLOSE_DB) {
        if (gateHoldUntil === 0) gateHoldUntil = nowMs + GATE_HOLD_MS;
        if (nowMs >= gateHoldUntil) {
          gateOpen = false;
          gateHoldUntil = 0;
        }
      } else {
        gateHoldUntil = 0;
      }
    }
    e.gateGain.gain.setTargetAtTime(gateOpen ? 1 : 0.0001, nowSec, gateOpen ? 0.008 : 0.04);
  }

  // Output meter: measures what actually goes to the speaker.
  e.meterAnalyser.getFloatTimeDomainData(e.meterBuffer);
  const outputDb = toDb(rms(e.meterBuffer));
  const raw = clamp((outputDb - METER_FLOOR_DB) / (METER_CEIL_DB - METER_FLOOR_DB), 0, 1) * 100;
  meterLevel = raw >= meterLevel ? raw : meterLevel * 0.88 + raw * 0.12;
  if (meterLevel < 0.3) meterLevel = 0;
  el.vuFill.style.transform = `scaleX(${(meterLevel / 100).toFixed(3)})`;
  el.vu.setAttribute('aria-valuenow', String(Math.round(meterLevel)));

  e.raf = requestAnimationFrame(tick);
}

/* ---------- Start / stop ---------- */

function describeStartError(err: unknown): string {
  if (err instanceof StartupError) {
    return err.code === 'insecure'
      ? "Le micro a besoin d'une connexion sécurisée (HTTPS). Ouvrez l'application avec son adresse HTTPS."
      : "Ce navigateur ne donne pas accès au micro. Essayez Chrome, Safari ou Firefox.";
  }
  const name = err instanceof DOMException ? err.name : '';
  switch (name) {
    case 'NotAllowedError':
    case 'SecurityError':
      return "Accès au micro refusé. Autorisez le micro pour ce site dans le navigateur (icône à gauche de l'adresse), puis appuyez de nouveau.";
    case 'NotFoundError':
    case 'OverconstrainedError':
      return 'Aucun micro trouvé sur cet appareil.';
    case 'NotReadableError':
    case 'AbortError':
      return "Le micro est occupé ou ne répond pas. Fermez les autres applications qui l'utilisent, puis réessayez.";
    default:
      return 'Impossible de démarrer le micro. Vérifiez les autorisations, puis réessayez.';
  }
}

async function start(): Promise<void> {
  if (engine || starting) return;
  starting = true;
  clearMessage();
  render();

  let ctx: AudioContext | null = null;
  let stream: MediaStream | null = null;
  try {
    if (!window.isSecureContext) throw new StartupError('insecure');
    if (!navigator.mediaDevices?.getUserMedia || typeof AudioContext === 'undefined') {
      throw new StartupError('unsupported');
    }

    // Created synchronously inside the tap: mobile browsers need a user gesture.
    ctx = new AudioContext({ latencyHint: 'interactive' });

    stream = await navigator.mediaDevices.getUserMedia({
      audio: {
        echoCancellation: false,
        noiseSuppression: false,
        autoGainControl: false,
        channelCount: 1,
      },
      video: false,
    });

    await ctx.resume().catch(() => undefined);

    const source = ctx.createMediaStreamSource(stream);

    const highpass = ctx.createBiquadFilter();
    highpass.type = 'highpass';
    highpass.frequency.value = 90;
    highpass.Q.value = 0.7;

    const gateAnalyser = ctx.createAnalyser();
    gateAnalyser.fftSize = 1024;

    const gateGain = ctx.createGain();
    gateGain.gain.value = settings.gate ? 0.0001 : 1;

    const compressor = ctx.createDynamicsCompressor();
    compressor.threshold.value = -20;
    compressor.knee.value = 18;
    compressor.ratio.value = 8;
    compressor.attack.value = 0.003;
    compressor.release.value = 0.25;

    const master = ctx.createGain();
    master.gain.value = 0.0001;

    const meterAnalyser = ctx.createAnalyser();
    meterAnalyser.fftSize = 2048;
    meterAnalyser.smoothingTimeConstant = 0.6;

    source
      .connect(highpass)
      .connect(gateAnalyser)
      .connect(gateGain)
      .connect(compressor)
      .connect(master)
      .connect(meterAnalyser)
      .connect(ctx.destination);

    const e: Engine = {
      ctx,
      stream,
      source,
      gateAnalyser,
      gateGain,
      master,
      meterAnalyser,
      gateBuffer: new Float32Array(gateAnalyser.fftSize),
      meterBuffer: new Float32Array(meterAnalyser.fftSize),
      raf: 0,
    };

    engine = e;
    muted = false;
    talking = false;
    gateOpen = false;
    gateHoldUntil = 0;
    meterLevel = 0;

    applyGain();
    e.raf = requestAnimationFrame(tick);

    const track = stream.getAudioTracks()[0];
    track?.addEventListener('ended', onTrackEnded);
    el.micName.textContent = track?.label ? `Micro utilisé : ${track.label}` : 'Micro du téléphone';
    el.micName.hidden = false;

    void requestWakeLock();

    // The context creation and the stream are now owned by the engine.
    ctx = null;
    stream = null;
  } catch (err) {
    stream?.getTracks().forEach((track) => track.stop());
    if (ctx) void ctx.close().catch(() => undefined);
    setMessage(describeStartError(err), 'error');
  } finally {
    starting = false;
    render();
  }
}

function onTrackEnded(): void {
  if (!engine) return;
  stop();
  setMessage(
    'Le micro a été coupé (appel, autre application…). Appuyez de nouveau pour le réactiver.',
    'info',
  );
}

function stop(): void {
  const e = engine;
  if (!e) return;
  engine = null;

  cancelAnimationFrame(e.raf);
  e.stream.getAudioTracks().forEach((track) => track.stop());
  e.source.disconnect();
  try {
    e.meterAnalyser.disconnect();
  } catch {
    // Already disconnected.
  }
  void e.ctx.close().catch(() => undefined);
  void releaseWakeLock();

  muted = false;
  talking = false;
  gateOpen = false;
  gateHoldUntil = 0;

  el.micName.hidden = true;
  el.micName.textContent = '';
  resetMeter();
  render();
}

/* ---------- Interactions ---------- */

function setTalking(value: boolean): void {
  if (talking === value) return;
  talking = value;
  resumeIfNeeded();
  applyGain();
  render();
}

el.mainBtn.addEventListener('click', () => {
  if (starting) return;
  if (!engine) {
    void start();
    return;
  }
  if (settings.mode === 'open') {
    muted = !muted;
    resumeIfNeeded();
    applyGain();
    render();
  }
});

// Push-to-talk: hold to talk. Pointer events cover touch, pen and mouse.
el.mainBtn.addEventListener('pointerdown', (event) => {
  if (!engine || settings.mode !== 'ptt' || starting) return;
  if (event.button !== 0) return;
  try {
    el.mainBtn.setPointerCapture(event.pointerId);
  } catch {
    // Capture is a nice-to-have; holding still works without it.
  }
  setTalking(true);
});

const releaseTalk = (): void => setTalking(false);
el.mainBtn.addEventListener('pointerup', releaseTalk);
el.mainBtn.addEventListener('pointercancel', releaseTalk);
el.mainBtn.addEventListener('lostpointercapture', releaseTalk);
el.mainBtn.addEventListener('contextmenu', (event) => event.preventDefault());

// Push-to-talk with a keyboard: hold Space or Enter.
el.mainBtn.addEventListener('keydown', (event) => {
  if (!engine || settings.mode !== 'ptt') return;
  if (event.key !== ' ' && event.key !== 'Enter') return;
  event.preventDefault();
  if (!event.repeat) setTalking(true);
});
el.mainBtn.addEventListener('keyup', (event) => {
  if (event.key !== ' ' && event.key !== 'Enter') return;
  if (engine && settings.mode === 'ptt') {
    event.preventDefault();
    setTalking(false);
  }
});
el.mainBtn.addEventListener('blur', () => setTalking(false));

el.stopBtn.addEventListener('click', () => {
  clearMessage();
  stop();
});

el.volume.addEventListener('input', () => {
  settings.volume = clamp(Number(el.volume.value) || 0, 0, MAX_VOLUME);
  syncVolumeUi();
  applyGain();
  saveSettings();
});

el.gate.addEventListener('change', () => {
  settings.gate = el.gate.checked;
  if (engine) {
    gateHoldUntil = 0;
    gateOpen = !settings.gate;
    engine.gateGain.gain.cancelScheduledValues(engine.ctx.currentTime);
    engine.gateGain.gain.setTargetAtTime(settings.gate ? 0.0001 : 1, engine.ctx.currentTime, 0.02);
  }
  saveSettings();
});

for (const input of el.modeInputs) {
  input.addEventListener('change', () => {
    if (!input.checked) return;
    settings.mode = input.value === 'ptt' ? 'ptt' : 'open';
    muted = false;
    talking = false;
    applyGain();
    saveSettings();
    render();
  });
}

// Mobile browsers may suspend audio and drop the wake lock when the tab is hidden.
document.addEventListener('visibilitychange', () => {
  if (!engine || document.visibilityState !== 'visible') return;
  resumeIfNeeded();
  if (!wakeLock) void requestWakeLock();
});

// Any tap while running unlocks audio if the browser suspended it.
document.addEventListener('pointerdown', resumeIfNeeded);

/* ---------- Boot ---------- */

function registerServiceWorker(): void {
  if (!import.meta.env.PROD || !('serviceWorker' in navigator)) return;
  window.addEventListener('load', () => {
    navigator.serviceWorker.register('./sw.js').catch(() => undefined);
  });
}

function init(): void {
  settings = loadSettings();
  el.volume.value = String(settings.volume);
  el.gate.checked = settings.gate;
  for (const input of el.modeInputs) input.checked = input.value === settings.mode;
  syncVolumeUi();
  resetMeter();
  render();
  registerServiceWorker();
}

init();

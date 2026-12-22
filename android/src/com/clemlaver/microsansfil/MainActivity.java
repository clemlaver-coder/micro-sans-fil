package com.clemlaver.microsansfil;

import android.Manifest;
import android.app.Activity;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.media.AudioDeviceCallback;
import android.media.AudioDeviceInfo;
import android.media.AudioManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;

/** Écran unique de l'application : micro du téléphone vers l'enceinte Bluetooth. */
public final class MainActivity extends Activity {
  private static final int REQ_AUDIO = 1;
  private static final String PREFS = "micro-sans-fil";
  private static final String K_MODE = "mode";
  private static final String K_VOLUME = "volume";
  private static final String K_GATE = "gate";

  private static final int MP = ViewGroup.LayoutParams.MATCH_PARENT;
  private static final int WC = ViewGroup.LayoutParams.WRAP_CONTENT;

  // Palette, identique à la version web.
  private static final int C_BG = 0xFF0D0719;
  private static final int C_TEXT = 0xFFF6F1FB;
  private static final int C_MUTED = 0xFFB9AECD;
  private static final int C_ACCENT = 0xFFF0ABFC;
  private static final int C_CARD = 0x0EFFFFFF;
  private static final int C_CARD_STROKE = 0x1AFFFFFF;
  private static final int C_DARK_TEXT = 0xFF190B26;

  private Handler mainHandler;
  private SharedPreferences prefs;
  private AudioManager audioManager;
  private AudioDeviceCallback deviceCallback;

  private TextView pill;
  private TextView message;
  private TextView hint;
  private TextView pctText;
  private TextView segOpen;
  private TextView segPtt;
  private TextView stopBtn;
  private TextView micName;
  private TextView outputText;
  private View stepsCard;
  private MeterView meter;
  private FrameLayout micButton;
  private MicIconView micIcon;
  private SeekBar volumeSeek;
  private Switch gateSwitch;

  private AudioEngine engine;
  private boolean running;
  private boolean starting;
  private boolean muted;
  private boolean talking;
  private boolean modePtt;
  private boolean gate;
  private int volume = 100;

  @Override
  protected void onCreate(Bundle savedInstanceState) {
    super.onCreate(savedInstanceState);
    mainHandler = new Handler(Looper.getMainLooper());
    prefs = getSharedPreferences(PREFS, MODE_PRIVATE);
    modePtt = "ptt".equals(prefs.getString(K_MODE, "open"));
    volume = Math.max(0, Math.min(150, prefs.getInt(K_VOLUME, 100)));
    gate = prefs.getBoolean(K_GATE, true);

    buildUi();
    initAudioInfo();
    render();
  }

  @Override
  protected void onDestroy() {
    if (audioManager != null && deviceCallback != null) {
      audioManager.unregisterAudioDeviceCallback(deviceCallback);
      deviceCallback = null;
    }
    stopEngine();
    super.onDestroy();
  }

  /* ---------- Construction de l'interface ---------- */

  private int dp(float value) {
    return Math.round(value * getResources().getDisplayMetrics().density);
  }

  private LinearLayout.LayoutParams full(float topDp, float bottomDp) {
    LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(MP, WC);
    p.setMargins(0, dp(topDp), 0, dp(bottomDp));
    return p;
  }

  private TextView label(String value, float sizeSp, int color, boolean bold) {
    TextView t = new TextView(this);
    t.setText(value);
    t.setTextSize(sizeSp);
    t.setTextColor(color);
    if (bold) t.setTypeface(Typeface.DEFAULT_BOLD);
    t.setLineSpacing(0f, 1.15f);
    return t;
  }

  private GradientDrawable bg(int fill, float radiusDp, float strokeDp, int strokeColor) {
    GradientDrawable d = new GradientDrawable();
    d.setColor(fill);
    d.setCornerRadius(dp(radiusDp));
    if (strokeDp > 0) d.setStroke(Math.max(1, dp(strokeDp)), strokeColor);
    return d;
  }

  private GradientDrawable grad(int[] colors, GradientDrawable.Orientation orientation, float radiusDp) {
    GradientDrawable d = new GradientDrawable(orientation, colors);
    d.setCornerRadius(dp(radiusDp));
    return d;
  }

  private void buildUi() {
    getWindow().setStatusBarColor(C_BG);
    getWindow().setNavigationBarColor(0xFF0B0616);

    ScrollView scroll = new ScrollView(this);
    scroll.setFillViewport(true);
    scroll.setBackgroundColor(C_BG);

    LinearLayout root = new LinearLayout(this);
    root.setOrientation(LinearLayout.VERTICAL);
    final int padH = dp(16);
    final int padTop = dp(18);
    final int padBottom = dp(28);
    root.setPadding(padH, padTop, padH, padBottom);
    root.setBackground(
        new GradientDrawable(
            GradientDrawable.Orientation.TOP_BOTTOM, new int[] {C_BG, 0xFF120A24, 0xFF0B0616}));
    // Android 15 dessine le contenu derrière les barres système : on ajoute la bonne marge.
    root.setOnApplyWindowInsetsListener(
        (v, insets) -> {
          int left;
          int top;
          int right;
          int bottom;
          if (Build.VERSION.SDK_INT >= 30) {
            android.graphics.Insets bars =
                insets.getInsets(
                    WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            left = bars.left;
            top = bars.top;
            right = bars.right;
            bottom = bars.bottom;
          } else {
            left = insets.getSystemWindowInsetLeft();
            top = insets.getSystemWindowInsetTop();
            right = insets.getSystemWindowInsetRight();
            bottom = insets.getSystemWindowInsetBottom();
          }
          v.setPadding(padH + left, padTop + top, padH + right, padBottom + bottom);
          return insets;
        });
    scroll.addView(root, new FrameLayout.LayoutParams(MP, WC));

    // ---- En-tête ----
    LinearLayout header = new LinearLayout(this);
    header.setOrientation(LinearLayout.HORIZONTAL);
    header.setGravity(Gravity.CENTER_VERTICAL);

    FrameLayout mark = new FrameLayout(this);
    mark.setBackground(
        grad(
            new int[] {0xFFE879F9, 0xFFFB7185, 0xFFFB923C},
            GradientDrawable.Orientation.TL_BR,
            14));
    MicIconView markIcon = new MicIconView(this);
    mark.addView(markIcon, new FrameLayout.LayoutParams(dp(24), dp(24), Gravity.CENTER));
    LinearLayout.LayoutParams markLp = new LinearLayout.LayoutParams(dp(44), dp(44));
    markLp.rightMargin = dp(12);
    header.addView(mark, markLp);

    LinearLayout titles = new LinearLayout(this);
    titles.setOrientation(LinearLayout.VERTICAL);
    titles.addView(label("Micro sans fil", 19f, C_TEXT, true));
    titles.addView(label("Téléphone → enceinte Bluetooth", 12f, C_MUTED, false));
    header.addView(titles, new LinearLayout.LayoutParams(0, WC, 1f));

    pill = label("Micro coupé", 11f, 0xFFD9CFE8, true);
    pill.setPadding(dp(12), dp(7), dp(12), dp(7));
    header.addView(pill);
    root.addView(header, full(0, 16));

    // ---- Message (erreur ou info) ----
    message = label("", 13f, 0xFFFECDD3, false);
    message.setPadding(dp(14), dp(12), dp(14), dp(12));
    message.setVisibility(View.GONE);
    root.addView(message, full(0, 14));

    // ---- Étapes de mise en route ----
    stepsCard = buildSteps();
    root.addView(stepsCard, full(0, 14));

    // ---- Vu-mètre ----
    LinearLayout meterWrap = new LinearLayout(this);
    meterWrap.setOrientation(LinearLayout.VERTICAL);
    meterWrap.setPadding(dp(4), 0, dp(4), 0);
    meter = new MeterView(this);
    meterWrap.addView(meter, new LinearLayout.LayoutParams(MP, dp(16)));

    LinearLayout scale = new LinearLayout(this);
    scale.setOrientation(LinearLayout.HORIZONTAL);
    scale.setPadding(0, dp(6), 0, 0);
    TextView doux = label("DOUX", 9f, C_MUTED, false);
    TextView fort = label("FORT", 9f, C_MUTED, false);
    doux.setLetterSpacing(0.08f);
    fort.setLetterSpacing(0.08f);
    scale.addView(doux, new LinearLayout.LayoutParams(0, WC, 1f));
    scale.addView(fort);
    meterWrap.addView(scale);
    root.addView(meterWrap, full(0, 10));

    // ---- Gros bouton micro ----
    LinearLayout control = new LinearLayout(this);
    control.setOrientation(LinearLayout.VERTICAL);
    control.setGravity(Gravity.CENTER_HORIZONTAL);
    control.setPadding(0, dp(8), 0, dp(2));

    micButton = new FrameLayout(this);
    micButton.setClickable(true);
    micButton.setFocusable(true);
    micIcon = new MicIconView(this);
    micButton.addView(micIcon, new FrameLayout.LayoutParams(dp(64), dp(64), Gravity.CENTER));
    micButton.setOnClickListener(v -> onMicClick());
    micButton.setOnTouchListener(this::onMicTouch);
    control.addView(micButton, new LinearLayout.LayoutParams(dp(180), dp(180)));

    hint = label("Appuyez pour activer le micro", 15f, 0xFFECE3F9, true);
    hint.setGravity(Gravity.CENTER);
    LinearLayout.LayoutParams hintLp = new LinearLayout.LayoutParams(MP, WC);
    hintLp.topMargin = dp(14);
    control.addView(hint, hintLp);
    root.addView(control);

    // ---- Réglages ----
    LinearLayout card = new LinearLayout(this);
    card.setOrientation(LinearLayout.VERTICAL);
    card.setPadding(dp(18), dp(16), dp(18), dp(16));
    card.setBackground(bg(C_CARD, 22, 1, C_CARD_STROKE));
    LinearLayout.LayoutParams cardLp = new LinearLayout.LayoutParams(MP, WC);
    cardLp.topMargin = dp(12);
    root.addView(card, cardLp);

    // Volume
    LinearLayout volHead = new LinearLayout(this);
    volHead.setOrientation(LinearLayout.HORIZONTAL);
    volHead.setGravity(Gravity.CENTER_VERTICAL);
    volHead.addView(
        label("Volume du micro", 13f, 0xFFEFE8FA, true), new LinearLayout.LayoutParams(0, WC, 1f));
    pctText = label(volume + " %", 13f, 0xFFF5D0FE, true);
    volHead.addView(pctText);
    card.addView(volHead);

    volumeSeek = new SeekBar(this);
    volumeSeek.setMax(30);
    volumeSeek.setProgress(volume / 5);
    volumeSeek.setProgressTintList(ColorStateList.valueOf(C_ACCENT));
    volumeSeek.setThumbTintList(ColorStateList.valueOf(0xFFFFFFFF));
    volumeSeek.setProgressBackgroundTintList(ColorStateList.valueOf(0x22FFFFFF));
    volumeSeek.setPadding(dp(4), dp(8), dp(4), dp(4));
    volumeSeek.setOnSeekBarChangeListener(
        new SeekBar.OnSeekBarChangeListener() {
          @Override
          public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
            volume = progress * 5;
            pctText.setText(volume + " %");
            if (engine != null) engine.setVolume(gainFor(volume));
            if (fromUser) prefs.edit().putInt(K_VOLUME, volume).apply();
          }

          @Override
          public void onStartTrackingTouch(SeekBar seekBar) {}

          @Override
          public void onStopTrackingTouch(SeekBar seekBar) {}
        });
    card.addView(volumeSeek, new LinearLayout.LayoutParams(MP, WC));

    // Mode
    TextView modeTitle = label("Mode", 13f, 0xFFEFE8FA, true);
    LinearLayout.LayoutParams modeTitleLp = new LinearLayout.LayoutParams(WC, WC);
    modeTitleLp.topMargin = dp(10);
    card.addView(modeTitle, modeTitleLp);

    LinearLayout segmented = new LinearLayout(this);
    segmented.setOrientation(LinearLayout.HORIZONTAL);
    segmented.setPadding(dp(4), dp(4), dp(4), dp(4));
    segmented.setBackground(bg(0x47000000, 16, 1, 0x12FFFFFF));
    LinearLayout.LayoutParams segLp = new LinearLayout.LayoutParams(MP, WC);
    segLp.topMargin = dp(8);
    card.addView(segmented, segLp);

    segOpen = label("Micro ouvert", 12.5f, C_MUTED, true);
    segPtt = label("Appuyer pour parler", 12.5f, C_MUTED, true);
    for (TextView seg : new TextView[] {segOpen, segPtt}) {
      seg.setGravity(Gravity.CENTER);
      seg.setPadding(dp(6), dp(11), dp(6), dp(11));
      segmented.addView(seg, new LinearLayout.LayoutParams(0, WC, 1f));
    }
    segOpen.setOnClickListener(v -> setMode(false));
    segPtt.setOnClickListener(v -> setMode(true));

    // Filtre anti-bruit
    LinearLayout gateRow = new LinearLayout(this);
    gateRow.setOrientation(LinearLayout.HORIZONTAL);
    gateRow.setGravity(Gravity.CENTER_VERTICAL);
    LinearLayout.LayoutParams gateRowLp = new LinearLayout.LayoutParams(MP, WC);
    gateRowLp.topMargin = dp(14);
    card.addView(gateRow, gateRowLp);

    gateSwitch = new Switch(this);
    gateSwitch.setChecked(gate);
    gateSwitch.setContentDescription("Filtre anti-bruit");
    gateSwitch.setOnCheckedChangeListener(
        (buttonView, isChecked) -> {
          gate = isChecked;
          if (engine != null) engine.setGate(gate);
          prefs.edit().putBoolean(K_GATE, gate).apply();
        });
    gateRow.addView(gateSwitch);

    LinearLayout gateTexts = new LinearLayout(this);
    gateTexts.setOrientation(LinearLayout.VERTICAL);
    gateTexts.setPadding(dp(8), 0, 0, 0);
    gateTexts.addView(label("Filtre anti-bruit", 13f, 0xFFEFE8FA, true));
    gateTexts.addView(
        label(
            "Coupe le souffle et le bruit de fond quand vous ne parlez pas.",
            11.5f,
            C_MUTED,
            false));
    gateRow.addView(gateTexts, new LinearLayout.LayoutParams(0, WC, 1f));

    // ---- Arrêter ----
    stopBtn = label("Arrêter le micro", 14f, 0xFFF3E9FF, true);
    stopBtn.setGravity(Gravity.CENTER);
    stopBtn.setPadding(dp(18), dp(13), dp(18), dp(13));
    stopBtn.setBackground(bg(0x0DFFFFFF, 16, 1, 0x24FFFFFF));
    stopBtn.setOnClickListener(
        v -> {
          clearMessage();
          stopEngine();
        });
    LinearLayout.LayoutParams stopLp = new LinearLayout.LayoutParams(MP, WC);
    stopLp.topMargin = dp(10);
    root.addView(stopBtn, stopLp);

    // ---- Infos micro / sortie ----
    micName = label("", 11.5f, C_MUTED, false);
    micName.setGravity(Gravity.CENTER);
    LinearLayout.LayoutParams micLp = new LinearLayout.LayoutParams(MP, WC);
    micLp.topMargin = dp(12);
    root.addView(micName, micLp);

    outputText = label("", 11.5f, C_MUTED, false);
    outputText.setGravity(Gravity.CENTER);
    LinearLayout.LayoutParams outLp = new LinearLayout.LayoutParams(MP, WC);
    outLp.topMargin = dp(4);
    root.addView(outputText, outLp);

    // ---- Conseils ----
    LinearLayout tips = new LinearLayout(this);
    tips.setOrientation(LinearLayout.VERTICAL);
    tips.setPadding(dp(18), dp(16), dp(18), dp(16));
    tips.setBackground(bg(C_CARD, 22, 1, C_CARD_STROKE));
    LinearLayout.LayoutParams tipsLp = new LinearLayout.LayoutParams(MP, WC);
    tipsLp.topMargin = dp(16);
    root.addView(tips, tipsLp);
    tips.addView(label("Conseils pour un bon son", 14f, C_TEXT, true));
    TextView tipsBody =
        label(
            "• Retard : le son Bluetooth arrive toujours avec un petit décalage (environ 0,2 s)."
                + " C'est normal.\n\n"
                + "• Larsen : gardez au moins 1 à 2 m entre le téléphone et l'enceinte.\n\n"
                + "• Volume : montez d'abord le son média du téléphone, puis réglez le curseur"
                + " ci-dessus.",
            12.5f,
            0xFFD9CFE8,
            false);
    LinearLayout.LayoutParams tipsBodyLp = new LinearLayout.LayoutParams(MP, WC);
    tipsBodyLp.topMargin = dp(10);
    tips.addView(tipsBody, tipsBodyLp);

    TextView note =
        label(
            "Application Android native — aucune connexion Internet nécessaire.",
            10.5f,
            0xFF9D92B5,
            false);
    note.setGravity(Gravity.CENTER);
    LinearLayout.LayoutParams noteLp = new LinearLayout.LayoutParams(MP, WC);
    noteLp.topMargin = dp(16);
    root.addView(note, noteLp);

    setContentView(scroll);
  }

  private View buildSteps() {
    LinearLayout card = new LinearLayout(this);
    card.setOrientation(LinearLayout.VERTICAL);
    card.setPadding(dp(18), dp(16), dp(18), dp(10));
    card.setBackground(bg(C_CARD, 22, 1, C_CARD_STROKE));
    card.addView(label("Comment faire", 14f, C_TEXT, true));

    String[] steps = {
      "Connectez votre enceinte en Bluetooth et montez le son du téléphone.",
      "Activez le micro et acceptez la demande d'accès au micro.",
      "Parlez près du téléphone : votre voix sort sur l'enceinte.",
    };
    for (int i = 0; i < steps.length; i++) {
      LinearLayout row = new LinearLayout(this);
      row.setOrientation(LinearLayout.HORIZONTAL);
      LinearLayout.LayoutParams rowLp = new LinearLayout.LayoutParams(MP, WC);
      rowLp.topMargin = dp(10);
      card.addView(row, rowLp);

      TextView num = label(String.valueOf(i + 1), 10f, 0xFFF5D0FE, true);
      num.setGravity(Gravity.CENTER);
      num.setBackground(bg(0x2EF0ABFC, 11, 0, 0));
      LinearLayout.LayoutParams numLp = new LinearLayout.LayoutParams(dp(22), dp(22));
      numLp.topMargin = dp(1);
      numLp.rightMargin = dp(10);
      row.addView(num, numLp);

      row.addView(
          label(steps[i], 12.5f, 0xFFE4DBF2, false), new LinearLayout.LayoutParams(0, WC, 1f));
    }
    return card;
  }

  /* ---------- Sortie audio (Bluetooth ou haut-parleur) ---------- */

  private void initAudioInfo() {
    audioManager = (AudioManager) getSystemService(AUDIO_SERVICE);
    if (audioManager != null) {
      deviceCallback =
          new AudioDeviceCallback() {
            @Override
            public void onAudioDevicesAdded(AudioDeviceInfo[] addedDevices) {
              updateAudioInfo();
            }

            @Override
            public void onAudioDevicesRemoved(AudioDeviceInfo[] removedDevices) {
              updateAudioInfo();
            }
          };
      audioManager.registerAudioDeviceCallback(deviceCallback, mainHandler);
    }
    updateAudioInfo();
  }

  private void updateAudioInfo() {
    if (outputText == null || audioManager == null) return;

    String wireless = null;
    for (AudioDeviceInfo d : audioManager.getDevices(AudioManager.GET_DEVICES_OUTPUTS)) {
      int type = d.getType();
      boolean isWireless =
          type == AudioDeviceInfo.TYPE_BLUETOOTH_A2DP
              || type == AudioDeviceInfo.TYPE_BLUETOOTH_SCO
              || type == AudioDeviceInfo.TYPE_BLE_HEADSET
              || type == AudioDeviceInfo.TYPE_BLE_SPEAKER;
      if (!isWireless) continue;
      String product = cleanName(d.getProductName());
      if (product != null) {
        wireless = product;
        break;
      }
      if (wireless == null) wireless = "Enceinte Bluetooth";
    }
    if (wireless != null) {
      outputText.setText("Sortie Bluetooth détectée : " + wireless);
      outputText.setTextColor(0xFFBBF7D0);
    } else {
      outputText.setText(
          "Aucune sortie Bluetooth détectée. Connectez votre enceinte : le son sortira sinon sur le"
              + " haut-parleur du téléphone.");
      outputText.setTextColor(C_MUTED);
    }

    String inputName = null;
    for (AudioDeviceInfo d : audioManager.getDevices(AudioManager.GET_DEVICES_INPUTS)) {
      if (d.getType() == AudioDeviceInfo.TYPE_BUILTIN_MIC) {
        String product = cleanName(d.getProductName());
        if (product != null) inputName = product;
      }
    }
    if (running) {
      micName.setText("Micro : " + (inputName != null ? inputName : "micro du téléphone"));
      micName.setVisibility(View.VISIBLE);
    } else {
      micName.setVisibility(View.GONE);
    }
  }

  private static String cleanName(CharSequence value) {
    if (value == null) return null;
    String s = value.toString().trim();
    if (s.isEmpty() || "unknown".equalsIgnoreCase(s)) return null;
    return s;
  }

  /* ---------- État et affichage ---------- */

  private static float gainFor(int percent) {
    return (float) Math.pow(percent / 100.0, 1.4);
  }

  private void setMessage(String text, boolean isError) {
    message.setText(text);
    message.setTextColor(isError ? 0xFFFECDD3 : 0xFFDBEAFE);
    message.setBackground(
        isError ? bg(0x24F43F5E, 16, 1, 0x59F43F5E) : bg(0x1F60A5FA, 16, 1, 0x5260A5FA));
    message.setVisibility(View.VISIBLE);
  }

  private void clearMessage() {
    message.setVisibility(View.GONE);
    message.setText("");
  }

  private void render() {
    final String state;
    if (!running) {
      state = starting ? "starting" : "idle";
    } else if (modePtt) {
      state = talking ? "talking" : "armed";
    } else {
      state = muted ? "muted" : "live";
    }

    // Pastille d'état.
    String pillText;
    int tone;
    switch (state) {
      case "starting":
        pillText = "Démarrage…";
        tone = 3;
        break;
      case "live":
        pillText = "En direct";
        tone = 1;
        break;
      case "muted":
        pillText = "Muet";
        tone = 2;
        break;
      case "armed":
        pillText = "Prêt à parler";
        tone = 3;
        break;
      case "talking":
        pillText = "En direct";
        tone = 1;
        break;
      default:
        pillText = "Micro coupé";
        tone = 0;
    }
    pill.setText(pillText);
    switch (tone) {
      case 1:
        pill.setTextColor(0xFFBBF7D0);
        pill.setBackground(bg(0x1F4ADE80, 999, 1, 0x594ADE80));
        break;
      case 2:
        pill.setTextColor(0xFFFECDD3);
        pill.setBackground(bg(0x24F43F5E, 999, 1, 0x66F43F5E));
        break;
      case 3:
        pill.setTextColor(0xFFF5D0FE);
        pill.setBackground(bg(0x21E879F9, 999, 1, 0x59E879F9));
        break;
      default:
        pill.setTextColor(0xFFD9CFE8);
        pill.setBackground(bg(0x12FFFFFF, 999, 1, 0x1FFFFFFF));
    }

    // Texte d'aide, icône et description pour l'accessibilité.
    String hintText;
    String description;
    switch (state) {
      case "starting":
        hintText = "Démarrage du micro…";
        description = "Démarrage du micro";
        break;
      case "live":
        hintText = "Micro ouvert — appuyez pour couper le son";
        description = "Couper le son du micro";
        break;
      case "muted":
        hintText = "Micro coupé — appuyez pour rouvrir";
        description = "Rouvrir le micro";
        break;
      case "armed":
        hintText = "Maintenez appuyé pour parler";
        description = "Maintenir pour parler";
        break;
      case "talking":
        hintText = "Parlez ! Relâchez pour arrêter";
        description = "Parler, relâchez pour arrêter";
        break;
      default:
        hintText = "Appuyez pour activer le micro";
        description = "Activer le micro";
    }
    hint.setText(hintText);
    micButton.setContentDescription(description);

    boolean showOff = "muted".equals(state);
    micIcon.setOff(showOff);
    micIcon.setIconColor(showOff ? 0xFFFDA4AF : 0xFFFFFFFF);

    // Fond du gros bouton selon l'état.
    if ("live".equals(state) || "talking".equals(state)) {
      micButton.setBackground(
          grad(
              new int[] {0xFFE879F9, 0xFFFB7185, 0xFFFB923C},
              GradientDrawable.Orientation.TL_BR,
              90));
    } else if ("muted".equals(state)) {
      micButton.setBackground(bg(0x0FFFFFFF, 90, 1.5f, 0x73F43F5E));
    } else if ("armed".equals(state)) {
      micButton.setBackground(bg(0x13FFFFFF, 90, 1.5f, 0x2EFFFFFF));
    } else {
      micButton.setBackground(bg(0x13FFFFFF, 90, 1.5f, 0x29FFFFFF));
    }
    micButton.setEnabled(!"starting".equals(state));
    micButton.setAlpha("starting".equals(state) ? 0.7f : 1f);

    stepsCard.setVisibility(running || starting ? View.GONE : View.VISIBLE);
    stopBtn.setVisibility(running ? View.VISIBLE : View.GONE);

    // Segments de mode.
    segOpen.setTextColor(modePtt ? C_MUTED : C_DARK_TEXT);
    segOpen.setBackground(
        modePtt
            ? null
            : grad(new int[] {0xFFF0ABFC, 0xFFFDBA74}, GradientDrawable.Orientation.TL_BR, 12));
    segPtt.setTextColor(modePtt ? C_DARK_TEXT : C_MUTED);
    segPtt.setBackground(
        modePtt
            ? grad(new int[] {0xFFF0ABFC, 0xFFFDBA74}, GradientDrawable.Orientation.TL_BR, 12)
            : null);
    // On remet la marge interne : changer de fond peut la réinitialiser sur certains appareils.
    segOpen.setPadding(dp(6), dp(11), dp(6), dp(11));
    segPtt.setPadding(dp(6), dp(11), dp(6), dp(11));

    // L'écran reste allumé tant que le micro fonctionne.
    if (running) {
      getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    } else {
      getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }

    updateAudioInfo();
  }

  /* ---------- Micro : démarrage, arrêt, erreurs ---------- */

  private void onMicClick() {
    if (starting) return;
    if (!running) {
      startWithPermission();
      return;
    }
    if (!modePtt) {
      muted = !muted;
      if (engine != null) engine.setOutputOpen(!muted);
      render();
    }
  }

  private boolean onMicTouch(View v, MotionEvent event) {
    int action = event.getActionMasked();

    // Mode « appuyer pour parler » : le son n'est ouvert que pendant l'appui.
    if (running && modePtt) {
      switch (action) {
        case MotionEvent.ACTION_DOWN:
          v.setPressed(true);
          v.animate().scaleX(0.96f).scaleY(0.96f).setDuration(90).start();
          setTalking(true);
          return true;
        case MotionEvent.ACTION_UP:
          v.setPressed(false);
          v.animate().scaleX(1f).scaleY(1f).setDuration(90).start();
          setTalking(false);
          v.performClick();
          return true;
        case MotionEvent.ACTION_CANCEL:
          v.setPressed(false);
          v.animate().scaleX(1f).scaleY(1f).setDuration(90).start();
          setTalking(false);
          return true;
        default:
          return true;
      }
    }

    // Effet d'appui dans les autres états.
    if (action == MotionEvent.ACTION_DOWN) {
      v.animate().scaleX(0.96f).scaleY(0.96f).setDuration(90).start();
    } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
      v.animate().scaleX(1f).scaleY(1f).setDuration(90).start();
    }
    return false;
  }

  private void setTalking(boolean value) {
    if (talking == value) return;
    talking = value;
    if (engine != null) engine.setOutputOpen(value);
    render();
  }

  private void setMode(boolean ptt) {
    modePtt = ptt;
    muted = false;
    talking = false;
    prefs.edit().putString(K_MODE, ptt ? "ptt" : "open").apply();
    if (engine != null) engine.setOutputOpen(!ptt);
    render();
  }

  private void startWithPermission() {
    if (checkSelfPermission(Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED) {
      startEngine();
    } else {
      requestPermissions(new String[] {Manifest.permission.RECORD_AUDIO}, REQ_AUDIO);
    }
  }

  @Override
  public void onRequestPermissionsResult(
      int requestCode, String[] permissions, int[] grantResults) {
    super.onRequestPermissionsResult(requestCode, permissions, grantResults);
    if (requestCode != REQ_AUDIO) return;
    boolean granted = grantResults.length > 0 && grantResults[0] == PackageManager.PERMISSION_GRANTED;
    if (granted) {
      startEngine();
    } else {
      setMessage(
          "Accès au micro refusé. Autorisez le micro dans les réglages de l'application, puis"
              + " réessayez.",
          true);
      render();
    }
  }

  private void startEngine() {
    if (running || starting) return;
    starting = true;
    clearMessage();
    render();

    AudioEngine launched =
        new AudioEngine(
            new AudioEngine.Listener() {
              @Override
              public void onMeter(float level) {
                mainHandler.post(
                    () -> {
                      if (running) meter.setLevel(level);
                    });
              }

              @Override
              public void onError(String text) {
                mainHandler.post(() -> onEngineError(text));
              }
            });

    try {
      launched.start();
      launched.setGate(gate);
      launched.setVolume(gainFor(volume));
      launched.setOutputOpen(!modePtt);
      engine = launched;
      running = true;
      muted = false;
      talking = false;
    } catch (Exception ex) {
      engine = null;
      running = false;
      setMessage(describeError(ex), true);
    } finally {
      starting = false;
      render();
    }
  }

  private void stopEngine() {
    if (engine != null) {
      AudioEngine e = engine;
      engine = null;
      e.stop();
    }
    running = false;
    starting = false;
    muted = false;
    talking = false;
    if (meter != null) meter.setLevel(0f);
    if (hint != null) render();
  }

  private void onEngineError(String text) {
    if (!running) return;
    if (engine != null) {
      AudioEngine e = engine;
      engine = null;
      e.stop();
    }
    running = false;
    muted = false;
    talking = false;
    meter.setLevel(0f);
    setMessage(text, true);
    render();
  }

  private String describeError(Exception ex) {
    if (ex instanceof SecurityException) {
      return "Accès au micro refusé. Autorisez le micro dans les réglages de l'application, puis"
          + " réessayez.";
    }
    String messageText = ex.getMessage();
    if (messageText != null && !messageText.isEmpty()) return messageText;
    return "Impossible de démarrer le micro. Vérifiez qu'aucune autre application ne l'utilise,"
        + " puis réessayez.";
  }
}

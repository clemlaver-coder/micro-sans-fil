// Micro sans fil — version PC Windows.
// Capture le micro de l'ordinateur et l'envoie sur la sortie audio par défaut de Windows
// (l'enceinte branchée en jack, ou un casque). Interface dessinée avec GDI, sans dépendance.
#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <dwmapi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <string>

#include "audio_engine.h"
#include "resource.h"

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

namespace {

constexpr UINT WM_APP_METER = WM_APP + 1;
constexpr UINT WM_APP_ERROR = WM_APP + 2;
constexpr UINT_PTR TIMER_DEVICES = 1;
constexpr UINT_PTR TIMER_CALIB = 2;

// Dimensions logiques de la fenêtre (échelle 1 = 96 ppp).
constexpr float LW = 480.f;
constexpr float LH = 740.f;

inline COLORREF hexc(unsigned rgb) {
  return RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

const COLORREF C_BG = hexc(0x0D0719);
const COLORREF C_BG2 = hexc(0x120A24);
const COLORREF C_BG3 = hexc(0x0B0616);
const COLORREF C_TEXT = hexc(0xF6F1FB);
const COLORREF C_MUTED = hexc(0xB9AECD);
const COLORREF C_SOFT = hexc(0xD9CFE8);
const COLORREF C_ACCENT = hexc(0xF0ABFC);
const COLORREF C_ACCENT2 = hexc(0xFB923C);
const COLORREF C_ABRICOT = hexc(0xFDBA74);
const COLORREF C_PINK = hexc(0xE879F9);
const COLORREF C_CORAL = hexc(0xFB7185);
const COLORREF C_CARD = hexc(0x1A1526);
const COLORREF C_CARD_BORDER = hexc(0x252030);
const COLORREF C_GREEN_TXT = hexc(0xBBF7D0);
const COLORREF C_GREEN_BG = hexc(0x142125);
const COLORREF C_GREEN_BORDER = hexc(0x22523D);
const COLORREF C_RED_TXT = hexc(0xFECDD3);
const COLORREF C_RED_BG = hexc(0x2E0F23);
const COLORREF C_RED_BORDER = hexc(0x691D35);
const COLORREF C_ACCENT_BG = hexc(0x291636);
const COLORREF C_ACCENT_BORDER = hexc(0x5A2F67);

// Repères de mise en page (coordonnées logiques).
constexpr float CARD_L = 16.f;
constexpr float CARD_R = 464.f;
constexpr float CARD_TOP = 60.f;
constexpr float CARD_BOTTOM = 166.f;
constexpr float METER_TOP = 175.f;
constexpr float METER_BOTTOM = 189.f;
constexpr float BTN_CX = 240.f;
constexpr float BTN_CY = 277.f;
constexpr float BTN_R = 63.f;
constexpr float SLIDER_MIN_X = 42.f;
constexpr float SLIDER_MAX_X = 438.f;
constexpr float SLIDER_CY = 420.f;
constexpr float SEG_TOP = 452.f;
constexpr float SEG_BOTTOM = 484.f;
constexpr float SEG_MID = 240.f;
constexpr float GATE_TOP = 496.f;
constexpr float GATE_BOTTOM = 528.f;
constexpr float THRESH_CY = 566.f;
constexpr float CALIB_TOP = 586.f;
constexpr float CALIB_BOTTOM = 614.f;
constexpr float STOP_TOP = 634.f;
constexpr float STOP_BOTTOM = 670.f;

enum Hover {
  H_NONE = 0,
  H_MIC = 1,
  H_SLIDER = 2,
  H_SEG_OPEN = 3,
  H_SEG_PTT = 4,
  H_GATE = 5,
  H_STOP = 6,
  H_THRESH = 7,
  H_CALIB = 8
};

enum class State { Idle, Starting, Live, Muted, Armed, Talking };

struct App {
  HWND hwnd = nullptr;
  HINSTANCE inst = nullptr;
  AudioEngine engine;

  bool running = false;
  bool starting = false;
  bool muted = false;
  bool talking = false;
  bool modePtt = false;
  bool gateOn = true;
  int volume = 100;
  double gateDb = AudioProcessor::DEFAULT_GATE_DB;
  bool calibrating = false;
  float meter = 0.f;
  float scale = 1.f;

  std::wstring errorText;
  std::wstring inName;
  std::wstring outName;

  HFONT fTitle = nullptr;
  HFONT fSub = nullptr;
  HFONT fPill = nullptr;
  HFONT fCard = nullptr;
  HFONT fBody = nullptr;
  HFONT fSmall = nullptr;
  HFONT fHint = nullptr;
  HFONT fPct = nullptr;
  HFONT fTiny = nullptr;
  HFONT fNote = nullptr;
  HFONT fSeg = nullptr;
  HFONT fBtn = nullptr;

  int hover = H_NONE;
  bool draggingSlider = false;
  bool draggingThresh = false;
  bool tracking = false;
  float mouseX = -1.f;
  float mouseY = -1.f;
};

App g_app;
HCURSOR g_arrow = nullptr;
HCURSOR g_hand = nullptr;

int S(float v) {
  return static_cast<int>(std::lround(v * g_app.scale));
}

HPEN makeRoundPen(COLORREF color, int width) {
  LOGBRUSH lb{};
  lb.lbStyle = BS_SOLID;
  lb.lbColor = color;
  lb.lbHatch = 0;
  return ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND,
                      static_cast<DWORD>(std::max(1, width)), &lb, 0, nullptr);
}

COLORREF lerpColor(COLORREF a, COLORREF b, float t) {
  auto lerp = [t](int x, int y) { return static_cast<int>(std::lround(x + (y - x) * t)); };
  return RGB(lerp(GetRValue(a), GetRValue(b)), lerp(GetGValue(a), GetGValue(b)),
             lerp(GetBValue(a), GetBValue(b)));
}

// Petite couche de dessin GDI en coordonnées logiques.
struct Gfx {
  HDC dc;
  float s;

  RECT rect(float l, float t, float r, float b) const {
    RECT rc{S(l), S(t), S(r), S(b)};
    return rc;
  }

  void gradFill(HRGN clip, RECT rc, COLORREF c1, COLORREF c2, bool horizontal) {
    int saved = 0;
    if (clip) {
      saved = SaveDC(dc);
      ExtSelectClipRgn(dc, clip, RGN_AND);
    }
    TRIVERTEX v[2];
    v[0].x = rc.left;
    v[0].y = rc.top;
    v[0].Red = static_cast<COLOR16>(GetRValue(c1) << 8);
    v[0].Green = static_cast<COLOR16>(GetGValue(c1) << 8);
    v[0].Blue = static_cast<COLOR16>(GetBValue(c1) << 8);
    v[0].Alpha = 0;
    v[1].x = rc.right;
    v[1].y = rc.bottom;
    v[1].Red = static_cast<COLOR16>(GetRValue(c2) << 8);
    v[1].Green = static_cast<COLOR16>(GetGValue(c2) << 8);
    v[1].Blue = static_cast<COLOR16>(GetBValue(c2) << 8);
    v[1].Alpha = 0;
    GRADIENT_RECT g{0, 1};
    GradientFill(dc, v, 2, &g, 1, horizontal ? GRADIENT_FILL_RECT_H : GRADIENT_FILL_RECT_V);
    if (clip) RestoreDC(dc, saved);
  }

  void fillRound(float l, float t, float r, float b, float rad, COLORREF fill,
                 COLORREF stroke = CLR_INVALID, float sw = 1.f) {
    RECT rc = rect(l, t, r, b);
    int d = S(rad * 2.f);
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = stroke == CLR_INVALID ? static_cast<HPEN>(GetStockObject(NULL_PEN))
                                     : CreatePen(PS_SOLID, std::max(1, S(sw)), stroke);
    HGDIOBJ ob = SelectObject(dc, br);
    HGDIOBJ op = SelectObject(dc, pen);
    RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, d, d);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    if (stroke != CLR_INVALID) DeleteObject(pen);
    DeleteObject(br);
  }

  void gradRound3(float l, float t, float r, float b, float rad, COLORREF c1, COLORREF c2,
                  COLORREF c3) {
    int l0 = S(l), t0 = S(t), r0 = S(r) + 1, b0 = S(b) + 1;
    HRGN rgn = CreateRoundRectRgn(l0, t0, r0, b0, S(rad * 2.f), S(rad * 2.f));
    int mid = (l0 + r0) / 2;
    gradFill(rgn, RECT{l0, t0, mid, b0}, c1, c2, true);
    gradFill(rgn, RECT{mid, t0, r0, b0}, c2, c3, true);
    DeleteObject(rgn);
  }

  void gradRound(float l, float t, float r, float b, float rad, COLORREF c1, COLORREF c2) {
    int l0 = S(l), t0 = S(t), r0 = S(r) + 1, b0 = S(b) + 1;
    HRGN rgn = CreateRoundRectRgn(l0, t0, r0, b0, S(rad * 2.f), S(rad * 2.f));
    gradFill(rgn, RECT{l0, t0, r0, b0}, c1, c2, true);
    DeleteObject(rgn);
  }

  void ellipse(float cx, float cy, float rad, COLORREF fill,
               COLORREF stroke = CLR_INVALID, float sw = 1.f) {
    RECT rc = rect(cx - rad, cy - rad, cx + rad, cy + rad);
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = stroke == CLR_INVALID ? static_cast<HPEN>(GetStockObject(NULL_PEN))
                                     : CreatePen(PS_SOLID, std::max(1, S(sw)), stroke);
    HGDIOBJ ob = SelectObject(dc, br);
    HGDIOBJ op = SelectObject(dc, pen);
    Ellipse(dc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    if (stroke != CLR_INVALID) DeleteObject(pen);
    DeleteObject(br);
  }

  void gradEllipse3(float cx, float cy, float rad, COLORREF c1, COLORREF c2, COLORREF c3) {
    int l0 = S(cx - rad), t0 = S(cy - rad), r0 = S(cx + rad), b0 = S(cy + rad);
    HRGN rgn = CreateEllipticRgn(l0, t0, r0 + 1, b0 + 1);
    int mid = (l0 + r0) / 2;
    gradFill(rgn, RECT{l0, t0, mid, b0 + 1}, c1, c2, true);
    gradFill(rgn, RECT{mid, t0, r0 + 1, b0 + 1}, c2, c3, true);
    DeleteObject(rgn);
  }

  void text(const wchar_t* str, float l, float t, float r, float b, COLORREF color, HFONT font,
            UINT flags) {
    RECT rc = rect(l, t, r, b);
    HGDIOBJ of = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, str, -1, &rc, flags | DT_NOPREFIX);
    SelectObject(dc, of);
  }

  float textWidth(const wchar_t* str, HFONT font) {
    SIZE sz{};
    HGDIOBJ of = SelectObject(dc, font);
    GetTextExtentPoint32W(dc, str, static_cast<int>(wcslen(str)), &sz);
    SelectObject(dc, of);
    return sz.cx / s;
  }

  // Message d'erreur centré verticalement dans une zone.
  void wrappedCentered(const wchar_t* str, float l, float t, float r, float b, COLORREF color,
                       HFONT font) {
    RECT rc = rect(l, t, r, b);
    HGDIOBJ of = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    RECT calc = rc;
    DrawTextW(dc, str, -1, &calc, DT_CALCRECT | DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
    int th = calc.bottom - calc.top;
    int avail = rc.bottom - rc.top;
    if (th < avail) {
      int off = (avail - th) / 2;
      rc.top += off;
    }
    DrawTextW(dc, str, -1, &rc, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(dc, of);
  }

  // Icône de micro : capsule, anse, tige et socle. size = hauteur totale, top = haut.
  void mic(float cx, float top, float size, COLORREF body, bool slash, COLORREF slashColor) {
    float u = size / 51.f;
    RECT rc = rect(cx - 11.5f * u, top, cx + 11.5f * u, top + 34.f * u);
    HBRUSH br = CreateSolidBrush(body);
    HGDIOBJ ob = SelectObject(dc, br);
    HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, S(23.f * u), S(23.f * u));
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(br);

    HPEN pen = makeRoundPen(body, S(4.2f * u));
    HGDIOBJ open = SelectObject(dc, pen);
    // Anse : demi-cercle inférieur, tracé par petits segments (sans ambiguïté d'angle GDI).
    POINT arcPts[25];
    const float acx = cx;
    const float acy = top + 25.f * u;
    const float ar = 17.f * u;
    for (int i = 0; i < 25; i++) {
      double ang = 3.14159265358979323846 * i / 24.0;
      arcPts[i].x = S(acx + ar * static_cast<float>(std::cos(ang)));
      arcPts[i].y = S(acy + ar * static_cast<float>(std::sin(ang)));
    }
    Polyline(dc, arcPts, 25);
    MoveToEx(dc, S(cx), S(top + 42.f * u), nullptr);
    LineTo(dc, S(cx), S(top + 46.5f * u));
    MoveToEx(dc, S(cx - 10.f * u), S(top + 47.f * u), nullptr);
    LineTo(dc, S(cx + 10.f * u), S(top + 47.f * u));
    SelectObject(dc, open);
    DeleteObject(pen);

    if (slash) {
      HPEN sp = makeRoundPen(slashColor, S(4.6f * u));
      HGDIOBJ o2 = SelectObject(dc, sp);
      MoveToEx(dc, S(cx + 15.f * u), S(top + 9.f * u), nullptr);
      LineTo(dc, S(cx - 15.f * u), S(top + 36.f * u));
      SelectObject(dc, o2);
      DeleteObject(sp);
    }
  }
};

/* ---------- Préférences (registre utilisateur) ---------- */

void loadPrefs(App& a) {
  HKEY key = nullptr;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Clemlaver\\MicroSansFil", 0, KEY_READ, &key) !=
      ERROR_SUCCESS) {
    return;
  }
  wchar_t mode[16]{};
  DWORD size = sizeof(mode);
  DWORD type = 0;
  if (RegQueryValueExW(key, L"Mode", nullptr, &type, reinterpret_cast<LPBYTE>(mode), &size) ==
          ERROR_SUCCESS &&
      type == REG_SZ) {
    a.modePtt = (wcscmp(mode, L"ptt") == 0);
  }
  DWORD vol = 100;
  DWORD dw = sizeof(DWORD);
  if (RegQueryValueExW(key, L"Volume", nullptr, &type, reinterpret_cast<LPBYTE>(&vol), &dw) ==
          ERROR_SUCCESS &&
      type == REG_DWORD) {
    a.volume = std::max(0, std::min(150, static_cast<int>(vol)));
  }
  DWORD gate = 1;
  dw = sizeof(DWORD);
  if (RegQueryValueExW(key, L"Gate", nullptr, &type, reinterpret_cast<LPBYTE>(&gate), &dw) ==
          ERROR_SUCCESS &&
      type == REG_DWORD) {
    a.gateOn = (gate != 0);
  }
  DWORD seuil = 0;
  dw = sizeof(DWORD);
  if (RegQueryValueExW(key, L"Seuil", nullptr, &type, reinterpret_cast<LPBYTE>(&seuil), &dw) ==
          ERROR_SUCCESS &&
      type == REG_DWORD) {
    int v = static_cast<int>(seuil);
    if (v < -60) v = -60;
    if (v > -20) v = -20;
    a.gateDb = v;
  }
  RegCloseKey(key);
}

void savePrefs(const App& a) {
  HKEY key = nullptr;
  if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Clemlaver\\MicroSansFil", 0, nullptr, 0,
                      KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS) {
    return;
  }
  const wchar_t* mode = a.modePtt ? L"ptt" : L"open";
  RegSetValueExW(key, L"Mode", 0, REG_SZ, reinterpret_cast<const BYTE*>(mode),
                 static_cast<DWORD>((wcslen(mode) + 1) * sizeof(wchar_t)));
  DWORD vol = static_cast<DWORD>(a.volume);
  DWORD gate = a.gateOn ? 1 : 0;
  RegSetValueExW(key, L"Volume", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&vol), sizeof(vol));
  RegSetValueExW(key, L"Gate", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&gate), sizeof(gate));
  DWORD seuil = static_cast<DWORD>(static_cast<int>(std::lround(a.gateDb)));
  RegSetValueExW(key, L"Seuil", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&seuil),
                 sizeof(seuil));
  RegCloseKey(key);
}

/* ---------- Noms des appareils audio ---------- */

std::wstring waveInName() {
  WAVEINCAPSW caps{};
  if (waveInGetDevCapsW(WAVE_MAPPER, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
    return caps.szPname;
  }
  return L"";
}

std::wstring waveOutName() {
  WAVEOUTCAPSW caps{};
  if (waveOutGetDevCapsW(WAVE_MAPPER, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
    return caps.szPname;
  }
  return L"";
}

void refreshDevices(App& a) {
  std::wstring in = waveInName();
  std::wstring out = waveOutName();
  if (in != a.inName || out != a.outName) {
    a.inName = in;
    a.outName = out;
    InvalidateRect(a.hwnd, nullptr, FALSE);
  }
}

/* ---------- Polices ---------- */

HFONT makeFont(float px, bool bold) {
  int h = -std::max(1, S(px));
  return CreateFontW(h, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                     OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                     DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

void createFonts(App& a) {
  a.fTitle = makeFont(20.f, true);
  a.fSub = makeFont(12.f, false);
  a.fPill = makeFont(11.f, true);
  a.fCard = makeFont(13.f, true);
  a.fBody = makeFont(12.f, false);
  a.fSmall = makeFont(11.5f, false);
  a.fHint = makeFont(15.f, true);
  a.fPct = makeFont(12.f, true);
  a.fTiny = makeFont(9.f, true);
  a.fNote = makeFont(10.f, false);
  a.fSeg = makeFont(12.f, true);
  a.fBtn = makeFont(13.f, true);
}

void deleteFonts(App& a) {
  HFONT* all[] = {&a.fTitle, &a.fSub, &a.fPill, &a.fCard, &a.fBody,
                  &a.fSmall, &a.fHint, &a.fPct, &a.fTiny, &a.fNote,
                  &a.fSeg, &a.fBtn};
  for (HFONT* f : all) {
    if (*f) DeleteObject(*f);
    *f = nullptr;
  }
}

/* ---------- État ---------- */

State stateOf(const App& a) {
  if (!a.running) return a.starting ? State::Starting : State::Idle;
  if (a.modePtt) return a.talking ? State::Talking : State::Armed;
  return a.muted ? State::Muted : State::Live;
}

float gainFor(int percent) {
  return static_cast<float>(std::pow(percent / 100.0, 1.4));
}

int hitTest(const App& a, float mx, float my) {
  if (!a.starting && !a.calibrating) {
    float dx = mx - BTN_CX;
    float dy = my - BTN_CY;
    float rr = BTN_R + 6.f;
    if (dx * dx + dy * dy <= rr * rr) return H_MIC;
  }
  if (mx >= 28.f && mx <= 452.f && my >= 408.f && my <= 434.f) return H_SLIDER;
  if (mx >= 34.f && mx <= 446.f && my >= SEG_TOP && my <= SEG_BOTTOM) {
    return mx < SEG_MID ? H_SEG_OPEN : H_SEG_PTT;
  }
  if (mx >= 34.f && mx <= 446.f && my >= GATE_TOP && my <= GATE_BOTTOM) return H_GATE;
  if (mx >= 28.f && mx <= 452.f && my >= 554.f && my <= 580.f) return H_THRESH;
  if (!a.calibrating && mx >= 34.f && mx <= 446.f && my >= CALIB_TOP && my <= CALIB_BOTTOM) {
    return H_CALIB;
  }
  if (a.running && !a.calibrating && mx >= CARD_L && mx <= CARD_R && my >= STOP_TOP &&
      my <= STOP_BOTTOM) {
    return H_STOP;
  }
  return H_NONE;
}

/* ---------- Dessin ---------- */

void paint(App& a, HDC dc, int cw, int ch) {
  Gfx g{dc, a.scale};
  const State st = stateOf(a);
  const bool cal = a.calibrating;

  // Fond en dégradé.
  g.gradFill(nullptr, RECT{0, 0, cw, ch / 2 + 1}, C_BG, C_BG2, false);
  g.gradFill(nullptr, RECT{0, ch / 2, cw, ch}, C_BG2, C_BG3, false);

  // ---- En-tête ----
  g.gradRound3(CARD_L, 12.f, 56.f, 52.f, 13.f, C_PINK, C_CORAL, C_ACCENT2);
  g.mic(36.f, 21.f, 24.f, RGB(255, 255, 255), false, C_BG);
  g.text(L"Micro sans fil", 68.f, 10.f, 345.f, 33.f, C_TEXT, a.fTitle,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  g.text(L"PC → enceinte filaire", 68.f, 32.f, 345.f, 50.f, C_MUTED, a.fSub,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE);

  const wchar_t* pillText = L"Micro coupé";
  COLORREF pillTxt = C_SOFT;
  COLORREF pillBg = hexc(0x1E1829);
  COLORREF pillBorder = hexc(0x2A2535);
  switch (st) {
    case State::Starting:
      pillText = L"Démarrage…";
      pillTxt = hexc(0xF5D0FE);
      pillBg = C_ACCENT_BG;
      pillBorder = C_ACCENT_BORDER;
      break;
    case State::Live:
    case State::Talking:
      pillText = L"En direct";
      pillTxt = C_GREEN_TXT;
      pillBg = C_GREEN_BG;
      pillBorder = C_GREEN_BORDER;
      break;
    case State::Muted:
      pillText = L"Muet";
      pillTxt = C_RED_TXT;
      pillBg = C_RED_BG;
      pillBorder = hexc(0x822340);
      break;
    case State::Armed:
      pillText = L"Prêt à parler";
      pillTxt = hexc(0xF5D0FE);
      pillBg = C_ACCENT_BG;
      pillBorder = C_ACCENT_BORDER;
      break;
    default:
      break;
  }
  if (cal) {
    pillText = L"Mesure du bruit…";
    pillTxt = hexc(0xF5D0FE);
    pillBg = C_ACCENT_BG;
    pillBorder = C_ACCENT_BORDER;
  }
  float pillW = g.textWidth(pillText, a.fPill) + 26.f;
  g.fillRound(CARD_R - pillW, 18.f, CARD_R, 46.f, 14.f, pillBg, pillBorder, 1.f);
  g.text(pillText, CARD_R - pillW, 18.f, CARD_R, 46.f, pillTxt, a.fPill,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  // ---- Carte « Comment faire » ou message d'erreur ----
  if (!a.errorText.empty()) {
    g.fillRound(CARD_L, CARD_TOP, CARD_R, CARD_BOTTOM, 18.f, C_RED_BG, C_RED_BORDER, 1.f);
    g.wrappedCentered(a.errorText.c_str(), CARD_L + 16.f, CARD_TOP + 12.f, CARD_R - 16.f,
                      CARD_BOTTOM - 12.f, C_RED_TXT, a.fBody);
  } else {
    g.fillRound(CARD_L, CARD_TOP, CARD_R, CARD_BOTTOM, 18.f, C_CARD, C_CARD_BORDER, 1.f);
    g.text(L"Comment faire", 34.f, 70.f, 446.f, 88.f, C_TEXT, a.fCard,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    const wchar_t* steps[3] = {
        L"Branchez l'enceinte sur la prise jack de l'ordinateur (ou un casque).",
        L"Appuyez sur le gros bouton et parlez près du micro.",
        L"Le son sort sur la sortie par défaut de Windows : celle de l'enceinte.",
    };
    for (int i = 0; i < 3; i++) {
      float y = 92.f + i * 20.f;
      wchar_t num[4];
      swprintf(num, 4, L"%d", i + 1);
      g.text(num, 34.f, y, 48.f, y + 18.f, C_ACCENT, a.fSmall,
             DT_LEFT | DT_VCENTER | DT_SINGLELINE);
      g.text(steps[i], 50.f, y, 446.f, y + 18.f, C_SOFT, a.fSmall,
             DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
  }

  // ---- Vu-mètre ----
  {
    const int segs = 56;
    float total = CARD_R - CARD_L;
    float gap = 3.f;
    float segW = (total - gap * (segs - 1)) / segs;
    float lit = a.meter * segs;
    for (int i = 0; i < segs; i++) {
      float x = CARD_L + i * (segW + gap);
      COLORREF color = hexc(0x2A2040);
      if (i < lit) color = lerpColor(C_ACCENT, C_ACCENT2, static_cast<float>(i) / (segs - 1));
      g.fillRound(x, METER_TOP + 2.f, x + segW, METER_BOTTOM, 2.f, color);
    }
    g.text(L"DOUX", CARD_L, METER_BOTTOM + 3.f, 100.f, METER_BOTTOM + 17.f, C_MUTED, a.fTiny,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    g.text(L"FORT", 380.f, METER_BOTTOM + 3.f, CARD_R, METER_BOTTOM + 17.f, C_MUTED, a.fTiny,
           DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
  }

  // ---- Gros bouton micro ----
  const bool micHover = a.hover == H_MIC;
  if (cal) {
    g.ellipse(BTN_CX, BTN_CY, BTN_R, hexc(0x1E182A), hexc(0x332A48), 1.6f);
  } else if (st == State::Live || st == State::Talking) {
    g.gradEllipse3(BTN_CX, BTN_CY, BTN_R, C_PINK, C_CORAL, C_ACCENT2);
    if (st == State::Talking) {
      g.ellipse(BTN_CX, BTN_CY, BTN_R + 7.f, CLR_INVALID, C_ACCENT, 3.f);
    } else if (micHover) {
      g.ellipse(BTN_CX, BTN_CY, BTN_R + 6.f, CLR_INVALID, hexc(0x66F0ABFC), 2.5f);
    }
  } else if (st == State::Muted) {
    g.ellipse(BTN_CX, BTN_CY, BTN_R, hexc(0x221627), hexc(0x752038), 1.8f);
  } else if (st == State::Armed) {
    g.ellipse(BTN_CX, BTN_CY, BTN_R, micHover ? hexc(0x2A2142) : hexc(0x221A34), hexc(0x4A3C63),
              1.8f);
  } else {
    g.ellipse(BTN_CX, BTN_CY, BTN_R, micHover ? hexc(0x2A2142) : hexc(0x1E182A), hexc(0x332A48),
              1.6f);
  }

  COLORREF body = RGB(255, 255, 255);
  bool slash = false;
  COLORREF slashColor = hexc(0x1B1226);
  if (cal) {
    body = C_MUTED;
  } else if (st == State::Muted) {
    body = hexc(0xFDA4AF);
    slash = true;
  } else if (st == State::Starting) {
    body = C_MUTED;
  } else if (st == State::Idle || st == State::Armed) {
    body = hexc(0xF4EEFC);
  }
  const float iconSize = 56.f;
  g.mic(BTN_CX, BTN_CY - iconSize * 0.47f, iconSize, body, slash, slashColor);

  // ---- Texte d'aide ----
  const wchar_t* hintText = L"Appuyez pour activer le micro";
  COLORREF hintColor = hexc(0xECE3F9);
  switch (st) {
    case State::Starting:
      hintText = L"Démarrage du micro…";
      hintColor = C_MUTED;
      break;
    case State::Live:
      hintText = L"Micro ouvert — appuyez pour couper le son";
      hintColor = RGB(255, 255, 255);
      break;
    case State::Muted:
      hintText = L"Micro coupé — appuyez pour rouvrir";
      hintColor = C_RED_TXT;
      break;
    case State::Armed:
      hintText = L"Maintenez appuyé pour parler";
      break;
    case State::Talking:
      hintText = L"Parlez ! Relâchez pour arrêter";
      hintColor = RGB(255, 255, 255);
      break;
    default:
      break;
  }
  if (cal) {
    hintText = L"Mesure du bruit ambiant… restez silencieux";
    hintColor = hexc(0xF5D0FE);
  }
  g.text(hintText, CARD_L, 348.f, CARD_R, 370.f, hintColor, a.fHint,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  // ---- Carte des réglages ----
  g.fillRound(CARD_L, 376.f, CARD_R, 624.f, 20.f, C_CARD, C_CARD_BORDER, 1.f);

  g.text(L"Volume du micro", 34.f, 388.f, 300.f, 406.f, C_TEXT, a.fCard,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  wchar_t pct[16];
  swprintf(pct, 16, L"%d %%", a.volume);
  g.text(pct, 346.f, 388.f, 446.f, 406.f, hexc(0xF5D0FE), a.fPct,
         DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

  {
    float t = a.volume / 150.f;
    float tx = SLIDER_MIN_X + t * (SLIDER_MAX_X - SLIDER_MIN_X);
    g.fillRound(SLIDER_MIN_X, SLIDER_CY - 3.f, SLIDER_MAX_X, SLIDER_CY + 3.f, 3.f,
                hexc(0x332A48));
    if (tx > SLIDER_MIN_X + 2.f) {
      g.fillRound(SLIDER_MIN_X, SLIDER_CY - 3.f, tx, SLIDER_CY + 3.f, 3.f, C_ACCENT);
    }
    g.ellipse(tx, SLIDER_CY, 8.f, RGB(255, 255, 255), C_PINK, 2.f);
  }

  g.text(L"Mode", 34.f, 432.f, 200.f, 448.f, C_TEXT, a.fCard,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  g.fillRound(34.f, SEG_TOP, 446.f, SEG_BOTTOM, 14.f, hexc(0x130F1B), hexc(0x2A2535), 1.f);

  const bool openSel = !a.modePtt;
  if (openSel) {
    g.gradRound(38.f, SEG_TOP + 4.f, 236.f, SEG_BOTTOM - 4.f, 11.f, C_ACCENT, C_ABRICOT);
  } else {
    g.gradRound(244.f, SEG_TOP + 4.f, 442.f, SEG_BOTTOM - 4.f, 11.f, C_ACCENT, C_ABRICOT);
  }
  COLORREF openTxt = openSel ? hexc(0x190B26)
                             : (a.hover == H_SEG_OPEN ? C_TEXT : C_MUTED);
  COLORREF pttTxt = !openSel ? hexc(0x190B26)
                             : (a.hover == H_SEG_PTT ? C_TEXT : C_MUTED);
  g.text(L"Micro ouvert", 38.f, SEG_TOP + 4.f, 236.f, SEG_BOTTOM - 4.f, openTxt, a.fSeg,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  g.text(L"Appuyer pour parler", 244.f, SEG_TOP + 4.f, 442.f, SEG_BOTTOM - 4.f, pttTxt, a.fSeg,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  // Interrupteur du filtre anti-bruit.
  {
    float swL = 34.f, swT = 501.f, swR = 76.f, swB = 525.f;
    float cy = (swT + swB) / 2.f;
    g.fillRound(swL, swT, swR, swB, 12.f, a.gateOn ? C_ACCENT : hexc(0x3A3049));
    g.ellipse(a.gateOn ? swR - 12.f : swL + 12.f, cy, 9.f, RGB(255, 255, 255));
    g.text(L"Filtre anti-bruit", 88.f, 496.f, 446.f, 512.f, C_TEXT, a.fCard,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    g.text(L"Coupe le souffle et le bruit de fond quand vous ne parlez pas.", 88.f, 512.f, 446.f,
           527.f, C_MUTED, a.fSmall, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  }

  // Seuil minimum du filtre anti-bruit.
  g.text(L"Seuil minimum", 34.f, 534.f, 260.f, 552.f, C_TEXT, a.fCard,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  wchar_t dbTxt[16];
  swprintf(dbTxt, 16, L"%d dB", static_cast<int>(std::lround(a.gateDb)));
  g.text(dbTxt, 300.f, 534.f, 446.f, 552.f, hexc(0xF5D0FE), a.fPct,
         DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
  {
    float t = static_cast<float>((a.gateDb + 60.0) / 40.0);
    if (t < 0.f) t = 0.f;
    if (t > 1.f) t = 1.f;
    float tx = SLIDER_MIN_X + t * (SLIDER_MAX_X - SLIDER_MIN_X);
    g.fillRound(SLIDER_MIN_X, THRESH_CY - 3.f, SLIDER_MAX_X, THRESH_CY + 3.f, 3.f,
                hexc(0x332A48));
    if (tx > SLIDER_MIN_X + 2.f) {
      g.fillRound(SLIDER_MIN_X, THRESH_CY - 3.f, tx, THRESH_CY + 3.f, 3.f,
                  a.gateOn ? C_ACCENT2 : hexc(0x6B5F80));
    }
    g.ellipse(tx, THRESH_CY, 8.f, RGB(255, 255, 255),
              a.gateOn ? C_ACCENT2 : hexc(0x6B5F80), 2.f);
  }

  // Bouton de mesure du bruit ambiant.
  {
    bool hov = a.hover == H_CALIB;
    COLORREF fill =
        a.calibrating ? hexc(0x1E182A) : (hov ? hexc(0x2A2142) : hexc(0x221A34));
    COLORREF border = a.calibrating ? hexc(0x332A48) : hexc(0x4A3C63);
    COLORREF txt = a.calibrating ? C_MUTED : C_TEXT;
    g.fillRound(34.f, CALIB_TOP, 446.f, CALIB_BOTTOM, 13.f, fill, border, 1.f);
    g.text(a.calibrating ? L"Mesure du bruit en cours…" : L"Mesurer le bruit ambiant", 34.f,
           CALIB_TOP, 446.f, CALIB_BOTTOM, txt, a.fSeg, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  }

  // ---- Arrêter le micro ----
  if (a.running) {
    bool hov = a.hover == H_STOP;
    g.fillRound(CARD_L, STOP_TOP, CARD_R, STOP_BOTTOM, 14.f, hov ? hexc(0x2A2138) : hexc(0x191425),
                hexc(0x2F2A39), 1.f);
    g.text(L"Arrêter le micro", CARD_L, STOP_TOP, CARD_R, STOP_BOTTOM, hexc(0xF3E9FF), a.fBtn,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  } else {
    g.fillRound(CARD_L, STOP_TOP, CARD_R, STOP_BOTTOM, 14.f, hexc(0x15101F), C_CARD_BORDER, 1.f);
    g.text(L"Arrêter le micro", CARD_L, STOP_TOP, CARD_R, STOP_BOTTOM, hexc(0x5E5473), a.fBtn,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  }

  // ---- Infos micro / sortie ----
  wchar_t line[256];
  swprintf(line, 256, L"Micro : %ls", a.inName.empty() ? L"micro par défaut" : a.inName.c_str());
  g.text(line, CARD_L, 680.f, CARD_R, 695.f, C_MUTED, a.fSmall,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  swprintf(line, 256, L"Sortie : %ls",
           a.outName.empty() ? L"sortie par défaut de Windows" : a.outName.c_str());
  g.text(line, CARD_L, 695.f, CARD_R, 710.f, hexc(0xA7F3D0), a.fSmall,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

  g.text(L"Application Windows native — aucune connexion Internet nécessaire.", CARD_L, 717.f,
         CARD_R, 731.f, hexc(0x9D92B5), a.fNote, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

} // namespace

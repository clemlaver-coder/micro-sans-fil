// Micro sans fil — version PC Windows : actions, fenêtre et point d'entrée.
// L'interface (constantes, App, Gfx, dessin) est dans ui.h.
#include "ui.h"

namespace {

/* ---------- Actions ---------- */

void startEngine(App& a) {
  if (a.running || a.starting) return;
  a.starting = true;
  a.errorText.clear();
  InvalidateRect(a.hwnd, nullptr, FALSE);
  UpdateWindow(a.hwnd);

  a.engine.setGate(a.gateOn);
  a.engine.setGateThresholdDb(a.gateDb);
  a.engine.setVolume(gainFor(a.volume));
  a.engine.setOutputOpen(!a.modePtt);

  std::wstring err;
  if (!a.engine.start(&err)) {
    a.starting = false;
    a.running = false;
    a.errorText = err;
  } else {
    a.starting = false;
    a.running = true;
    a.muted = false;
    a.talking = false;
    a.meter = 0.f;
  }
  InvalidateRect(a.hwnd, nullptr, FALSE);
}

void stopEngine(App& a) {
  a.engine.stop();
  a.running = false;
  a.starting = false;
  a.muted = false;
  a.talking = false;
  a.calibrating = false;
  a.meter = 0.f;
  if (a.hwnd) {
    KillTimer(a.hwnd, TIMER_CALIB);
    InvalidateRect(a.hwnd, nullptr, FALSE);
  }
}

void onEngineError(App& a) {
  if (!a.running) return;
  a.engine.stop();
  a.running = false;
  a.starting = false;
  a.muted = false;
  a.talking = false;
  a.calibrating = false;
  a.meter = 0.f;
  a.errorText = a.engine.lastError();
  if (a.errorText.empty()) {
    a.errorText =
        L"Le micro s'est arrêté de façon inattendue. Appuyez de nouveau pour réessayer.";
  }
  KillTimer(a.hwnd, TIMER_CALIB);
  InvalidateRect(a.hwnd, nullptr, FALSE);
}

void setMode(App& a, bool ptt) {
  a.modePtt = ptt;
  a.muted = false;
  a.talking = false;
  a.engine.setOutputOpen(!ptt);
  savePrefs(a);
  InvalidateRect(a.hwnd, nullptr, FALSE);
}

void updateSlider(App& a, float mx) {
  float t = (mx - SLIDER_MIN_X) / (SLIDER_MAX_X - SLIDER_MIN_X);
  if (t < 0.f) t = 0.f;
  if (t > 1.f) t = 1.f;
  int steps = static_cast<int>(std::lround(t * 30.f));
  int vol = steps * 5;
  if (vol != a.volume) {
    a.volume = vol;
    a.engine.setVolume(gainFor(vol));
    InvalidateRect(a.hwnd, nullptr, FALSE);
  }
}

void updateThresholdSlider(App& a, float mx) {
  float t = (mx - SLIDER_MIN_X) / (SLIDER_MAX_X - SLIDER_MIN_X);
  if (t < 0.f) t = 0.f;
  if (t > 1.f) t = 1.f;
  int db = -60 + static_cast<int>(std::lround(t * 40.f));
  if (db < -60) db = -60;
  if (db > -20) db = -20;
  if (db != static_cast<int>(std::lround(a.gateDb))) {
    a.gateDb = db;
    a.engine.setGateThresholdDb(a.gateDb);
    InvalidateRect(a.hwnd, nullptr, FALSE);
  }
}

void onCalibrate(App& a) {
  if (a.calibrating) return;
  if (!a.running) {
    a.errorText.clear();
    startEngine(a);
    if (!a.running) return;
  }
  a.calibrating = true;
  a.engine.beginCalibrate();
  SetTimer(a.hwnd, TIMER_CALIB, 100, nullptr);
  InvalidateRect(a.hwnd, nullptr, FALSE);
}

void onMicDown(App& a) {
  if (a.starting) return;
  if (!a.running) {
    a.errorText.clear();
    startEngine(a);
    return;
  }
  if (a.modePtt) {
    a.talking = true;
    a.engine.setOutputOpen(true);
    SetCapture(a.hwnd);
    InvalidateRect(a.hwnd, nullptr, FALSE);
  } else {
    a.muted = !a.muted;
    a.engine.setOutputOpen(!a.muted);
    InvalidateRect(a.hwnd, nullptr, FALSE);
  }
}

void onMeter(App& a, float level) {
  a.meter = std::max(0.f, std::min(1.f, level));
  if (a.running && a.hwnd) {
    RECT r{S(15.f), S(171.f), S(465.f), S(193.f)};
    InvalidateRect(a.hwnd, &r, FALSE);
  }
}

void meterCallback(void* ctx, float level) {
  App* a = static_cast<App*>(ctx);
  if (!a->hwnd) return;
  int value = static_cast<int>(std::lround(std::max(0.f, std::min(1.f, level)) * 1000.f));
  PostMessageW(a->hwnd, WM_APP_METER, 0, static_cast<LPARAM>(value));
}

void errorCallback(void* ctx) {
  App* a = static_cast<App*>(ctx);
  if (!a->hwnd) return;
  PostMessageW(a->hwnd, WM_APP_ERROR, 0, 0);
}

/* ---------- Fenêtre ---------- */

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    return TRUE;
  }

  App& a = g_app;
  switch (msg) {
    case WM_ERASEBKGND:
      return 1;

    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC hdc = BeginPaint(hwnd, &ps);
      RECT rc;
      GetClientRect(hwnd, &rc);
      if (rc.right > 0 && rc.bottom > 0) {
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
        HGDIOBJ ob = SelectObject(mem, bmp);
        paint(a, mem, rc.right, rc.bottom);
        BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, ob);
        DeleteObject(bmp);
        DeleteDC(mem);
      }
      EndPaint(hwnd, &ps);
      return 0;
    }

    case WM_MOUSEMOVE: {
      if (!a.tracking) {
        TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
        TrackMouseEvent(&tme);
        a.tracking = true;
      }
      a.mouseX = static_cast<float>(GET_X_LPARAM(lp)) / a.scale;
      a.mouseY = static_cast<float>(GET_Y_LPARAM(lp)) / a.scale;
      if (a.draggingSlider) {
        updateSlider(a, a.mouseX);
        return 0;
      }
      if (a.draggingThresh) {
        updateThresholdSlider(a, a.mouseX);
        return 0;
      }
      int h = hitTest(a, a.mouseX, a.mouseY);
      if (h != a.hover) {
        a.hover = h;
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    }

    case WM_MOUSELEAVE:
      a.tracking = false;
      if (a.hover != H_NONE) {
        a.hover = H_NONE;
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;

    case WM_SETCURSOR:
      if (LOWORD(lp) == HTCLIENT) {
        int h = hitTest(a, a.mouseX, a.mouseY);
        SetCursor(h != H_NONE ? g_hand : g_arrow);
        return TRUE;
      }
      break;

    case WM_LBUTTONDOWN: {
      SetFocus(hwnd);
      a.mouseX = static_cast<float>(GET_X_LPARAM(lp)) / a.scale;
      a.mouseY = static_cast<float>(GET_Y_LPARAM(lp)) / a.scale;
      int h = hitTest(a, a.mouseX, a.mouseY);
      if (h == H_SLIDER) {
        a.draggingSlider = true;
        SetCapture(hwnd);
        updateSlider(a, a.mouseX);
      } else if (h == H_THRESH) {
        a.draggingThresh = true;
        SetCapture(hwnd);
        updateThresholdSlider(a, a.mouseX);
      } else if (h == H_SEG_OPEN) {
        setMode(a, false);
      } else if (h == H_SEG_PTT) {
        setMode(a, true);
      } else if (h == H_GATE) {
        a.gateOn = !a.gateOn;
        a.engine.setGate(a.gateOn);
        savePrefs(a);
        InvalidateRect(hwnd, nullptr, FALSE);
      } else if (h == H_CALIB) {
        onCalibrate(a);
      } else if (h == H_STOP) {
        a.errorText.clear();
        stopEngine(a);
      } else if (h == H_MIC) {
        onMicDown(a);
      }
      return 0;
    }

    case WM_LBUTTONUP:
      if (a.draggingSlider) {
        a.draggingSlider = false;
        savePrefs(a);
        ReleaseCapture();
      }
      if (a.draggingThresh) {
        a.draggingThresh = false;
        savePrefs(a);
        ReleaseCapture();
      }
      if (a.talking) {
        a.talking = false;
        a.engine.setOutputOpen(false);
        ReleaseCapture();
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;

    case WM_CAPTURECHANGED:
      if (a.draggingSlider) {
        a.draggingSlider = false;
        savePrefs(a);
      }
      if (a.draggingThresh) {
        a.draggingThresh = false;
        savePrefs(a);
      }
      if (a.talking) {
        a.talking = false;
        a.engine.setOutputOpen(false);
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;

    case WM_MOUSEWHEEL: {
      POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      ScreenToClient(hwnd, &pt);
      float mx = static_cast<float>(pt.x) / a.scale;
      float my = static_cast<float>(pt.y) / a.scale;
      if (mx >= 28.f && mx <= 452.f && my >= 408.f && my <= 436.f) {
        int delta = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 5 : -5;
        int vol = std::max(0, std::min(150, a.volume + delta));
        if (vol != a.volume) {
          a.volume = vol;
          a.engine.setVolume(gainFor(vol));
          savePrefs(a);
          InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
      }
      if (mx >= 28.f && mx <= 452.f && my >= 554.f && my <= 580.f) {
        int delta = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1 : -1;
        int db = static_cast<int>(std::lround(a.gateDb)) + delta;
        db = std::max(-60, std::min(-20, db));
        if (db != static_cast<int>(std::lround(a.gateDb))) {
          a.gateDb = db;
          a.engine.setGateThresholdDb(a.gateDb);
          savePrefs(a);
          InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
      }
      break;
    }

    case WM_APP_METER:
      onMeter(a, static_cast<float>(static_cast<int>(lp)) / 1000.f);
      return 0;

    case WM_APP_ERROR:
      onEngineError(a);
      return 0;

    case WM_TIMER:
      if (wp == TIMER_DEVICES) {
        refreshDevices(a);
      } else if (wp == TIMER_CALIB) {
        if (!a.running || !a.engine.isCalibrating()) {
          KillTimer(hwnd, TIMER_CALIB);
          a.calibrating = false;
          double db = 0.0;
          if (a.running && a.engine.takeCalibrationDb(&db)) {
            int thr = static_cast<int>(std::lround(db + 6.0));
            thr = std::max(-60, std::min(-20, thr));
            a.gateDb = thr;
            a.engine.setGateThresholdDb(a.gateDb);
            savePrefs(a);
          }
          InvalidateRect(hwnd, nullptr, FALSE);
        }
      }
      return 0;

    case WM_DESTROY:
      KillTimer(hwnd, TIMER_DEVICES);
      KillTimer(hwnd, TIMER_CALIB);
      a.engine.stop();
      savePrefs(a);
      deleteFonts(a);
      a.hwnd = nullptr;
      PostQuitMessage(0);
      return 0;

    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

float computeScale() {
  HDC dc = GetDC(nullptr);
  int dpi = GetDeviceCaps(dc, LOGPIXELSX);
  ReleaseDC(nullptr, dc);
  float s = dpi / 96.0f;
  if (s < 1.0f) s = 1.0f;

  RECT work{};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
  float workW = static_cast<float>(work.right - work.left);
  float workH = static_cast<float>(work.bottom - work.top);
  // Laisse la place à la barre de titre et à une petite marge.
  if (LW * s > workW - 16.f) s = (workW - 16.f) / LW;
  if (LH * s > workH - 64.f) s = (workH - 64.f) / LH;
  if (s < 0.45f) s = 0.45f;
  return s;
}

} // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {
  g_arrow = LoadCursorW(nullptr, IDC_ARROW);
  g_hand = LoadCursorW(nullptr, IDC_HAND);

  App& a = g_app;
  a.inst = hInst;
  a.scale = computeScale();
  loadPrefs(a);
  createFonts(a);
  a.inName = waveInName();
  a.outName = waveOutName();
  a.engine.setListener(&a, &meterCallback, &errorCallback);

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = wndProc;
  wc.hInstance = hInst;
  wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP));
  wc.hCursor = g_arrow;
  wc.hbrBackground = CreateSolidBrush(C_BG);
  wc.lpszClassName = L"MicroSansFilWnd";
  if (!RegisterClassExW(&wc)) return 1;

  DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
  int cw = S(LW);
  int ch = S(LH);
  RECT wr{0, 0, cw, ch};
  AdjustWindowRectEx(&wr, style, FALSE, 0);
  int ww = wr.right - wr.left;
  int wh = wr.bottom - wr.top;
  RECT work{};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
  int x = work.left + ((work.right - work.left) - ww) / 2;
  int y = work.top + ((work.bottom - work.top) - wh) / 2;

  HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Micro sans fil", style, x, y, ww, wh, nullptr,
                              nullptr, hInst, &a);
  if (!hwnd) return 1;
  a.hwnd = hwnd;

  // Barre de titre sombre (Windows 10 1809+ et Windows 11).
  BOOL dark = TRUE;
  if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark)))) {
    DwmSetWindowAttribute(hwnd, 19, &dark, sizeof(dark));
  }

  ShowWindow(hwnd, SW_SHOWNORMAL);
  UpdateWindow(hwnd);
  SetTimer(hwnd, TIMER_DEVICES, 1500, nullptr);

  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  return static_cast<int>(msg.wParam);
}

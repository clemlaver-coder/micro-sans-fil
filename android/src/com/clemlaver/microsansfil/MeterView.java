package com.clemlaver.microsansfil;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Shader;
import android.view.View;

/** Barre de niveau du son envoyé à l'enceinte (0 = silence, 1 = fort). */
public final class MeterView extends View {
  private float level;
  private final Paint background = new Paint(Paint.ANTI_ALIAS_FLAG);
  private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
  private final RectF rect = new RectF();
  private final Path clip = new Path();
  private LinearGradient gradient;

  public MeterView(Context context) {
    super(context);
    background.setColor(0x14FFFFFF);
  }

  public void setLevel(float value) {
    float clamped = Math.max(0f, Math.min(1f, value));
    if (Math.abs(clamped - level) > 0.001f) {
      level = clamped;
      invalidate();
    }
  }

  @Override
  protected void onSizeChanged(int w, int h, int oldw, int oldh) {
    super.onSizeChanged(w, h, oldw, oldh);
    float radius = h / 2f;
    rect.set(0f, 0f, w, h);
    clip.reset();
    clip.addRoundRect(rect, radius, radius, Path.Direction.CW);
    gradient =
        new LinearGradient(
            0f,
            0f,
            w,
            0f,
            new int[] {0xFF34D399, 0xFFA3E635, 0xFFFBBF24, 0xFFFB923C, 0xFFF43F5E},
            new float[] {0f, 0.35f, 0.62f, 0.80f, 0.96f},
            Shader.TileMode.CLAMP);
    fill.setShader(gradient);
  }

  @Override
  protected void onDraw(Canvas canvas) {
    float radius = getHeight() / 2f;
    canvas.drawRoundRect(rect, radius, radius, background);
    if (gradient == null || level <= 0.004f) return;
    float width = Math.max(getHeight(), getWidth() * level);
    canvas.save();
    canvas.clipPath(clip);
    canvas.drawRoundRect(0f, 0f, width, getHeight(), radius, radius, fill);
    canvas.restore();
  }
}

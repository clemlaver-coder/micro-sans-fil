package com.clemlaver.microsansfil;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.View;

/** Icône de micro dessinée sur le canevas (version normale ou barrée). */
public final class MicIconView extends View {
  private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
  private final RectF arcRect = new RectF();
  private int color = 0xFFFFFFFF;
  private boolean off;

  public MicIconView(Context context) {
    super(context);
    paint.setStyle(Paint.Style.STROKE);
    paint.setStrokeCap(Paint.Cap.ROUND);
    paint.setStrokeJoin(Paint.Join.ROUND);
    paint.setColor(color);
  }

  public void setIconColor(int value) {
    if (color != value) {
      color = value;
      paint.setColor(value);
      invalidate();
    }
  }

  public void setOff(boolean value) {
    if (off != value) {
      off = value;
      invalidate();
    }
  }

  @Override
  protected void onDraw(Canvas canvas) {
    float size = Math.min(getWidth(), getHeight());
    if (size <= 0) return;
    float scale = size / 24f;
    canvas.save();
    canvas.translate((getWidth() - size) / 2f, (getHeight() - size) / 2f);
    canvas.scale(scale, scale);
    paint.setStrokeWidth(1.8f);
    paint.setColor(color);

    // Capsule du micro.
    canvas.drawRoundRect(9f, 2.5f, 15f, 14f, 3f, 3f, paint);
    // Anse.
    arcRect.set(5.5f, 5f, 18.5f, 18f);
    canvas.drawArc(arcRect, 0f, 180f, false, paint);
    // Tige et socle.
    canvas.drawLine(12f, 18f, 12f, 21f, paint);
    canvas.drawLine(8.5f, 21f, 15.5f, 21f, paint);
    // Barre de sourdine.
    if (off) {
      canvas.drawLine(4f, 3f, 20f, 21f, paint);
    }
    canvas.restore();
  }
}

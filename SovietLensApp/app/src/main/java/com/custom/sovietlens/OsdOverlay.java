package com.custom.sovietlens;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.view.View;

final class OsdOverlay extends View {
    final Hud hud = new Hud();
    private final Paint background = new Paint();
    private final Paint title = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint text = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint warn = new Paint(Paint.ANTI_ALIAS_FLAG);

    OsdOverlay(Context context) {
        super(context);
        background.setColor(Color.argb(176, 0, 0, 0));
        title.setColor(Color.rgb(255, 196, 64));
        text.setColor(Color.WHITE);
        warn.setColor(Color.rgb(255, 140, 96));
        title.setFakeBoldText(true);
    }

    protected void onDraw(Canvas canvas) {
        int width = getWidth();
        int height = getHeight();
        if (width < 20 || height < 20) {
            return;
        }
        float size = width / 38f;
        if (size < 13f) {
            size = 13f;
        }
        if (size > 22f) {
            size = 22f;
        }
        title.setTextSize(size + 1f);
        text.setTextSize(size);
        warn.setTextSize(size);
        float line = size * 1.38f;
        float top = 8f;
        float left = 12f;
        canvas.drawRect(4f, 4f, width - 4f, top + line * 5f + 10f, background);
        canvas.drawText(safe(hud.title), left, top + line, title);
        canvas.drawText(safe(hud.exposure), left, top + line * 2f, text);
        canvas.drawText(safe(hud.dof), left, top + line * 3f, text);
        canvas.drawText(safe(hud.status), left, top + line * 4f, hud.warning ? warn : text);
        text.setTextSize(size * 0.78f);
        canvas.drawText(safe(hud.hint), left, top + line * 5f, text);
    }

    private static String safe(String value) {
        return value == null ? "" : value;
    }

    static final class Hud {
        String title = "Soviet Lens";
        String exposure = "";
        String dof = "";
        String status = "";
        String hint = "вверх объектив  колесо f  AEL 0.71x  Fn ч/б  центр дистанция";
        boolean warning;
    }
}

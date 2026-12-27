package org.telegram.avntg;

import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.Typeface;
import android.view.View;

import java.io.InputStream;
import java.util.Arrays;
import java.util.Random;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public final class AvnTgWallpaperView extends View {

    private static final String WALLPAPER_DIR = "avntg_wallpapers";
    private static final ExecutorService LOADER = Executors.newSingleThreadExecutor();
    private static final String[] LOG_LINES = new String[]{
            "[NET] tls1.3 reality handshake ok",
            "[MEM] arena compact 0.8ms",
            "[CORE] avntg::stream_mask armed",
            "[SYNC] mtproto::dc2_ack rtt=28ms",
            "[SEC] zero-retention active",
            "[HEX] 0x7F4A..9C2B valid",
            "[VPS] loopback 127.0.0.1 ready",
            "[AI] prompt_cache hit=100%"
    };
    private static final String MATRIX_CHARS = "01ABCDEF#@$%&*+=<>/\\";

    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint scrimPaint = new Paint();
    private final Paint animScrimPaint = new Paint();
    private final Rect srcRect = new Rect();
    private final Rect dstRect = new Rect();
    private final Random random = new Random(0xA7076);

    private Bitmap cachedBitmap;
    private int loadedStaticIndex = -1;
    private boolean loadingBitmap;
    private boolean running;
    private float phase;
    private float[] colOffsets = new float[0];
    private float[] colSpeeds = new float[0];
    private float[] emberX = new float[32];
    private float[] emberY = new float[32];
    private float[] emberSpeed = new float[32];

    private final Runnable frameTask = new Runnable() {
        @Override
        public void run() {
            if (!running) {
                return;
            }
            phase += 0.033f;
            invalidate();
            postDelayed(this, 33L);
        }
    };

    public AvnTgWallpaperView(Context context) {
        super(context);
        scrimPaint.setColor(0x990A0A0D);
        animScrimPaint.setColor(0x550A0A0D);
        paint.setTypeface(Typeface.MONOSPACE);
        for (int i = 0; i < emberX.length; i++) {
            emberX[i] = random.nextFloat();
            emberY[i] = random.nextFloat();
            emberSpeed[i] = 0.002f + random.nextFloat() * 0.005f;
        }
        refreshFromConfig();
    }

    public void refreshFromConfig() {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null) {
            setVisibility(GONE);
            stopAnimation();
            return;
        }
        int kind = cfg.getWallpaperKind();
        if (kind == AvnTgConfig.WALLPAPER_DEFAULT) {
            setVisibility(GONE);
            stopAnimation();
            return;
        }
        setVisibility(VISIBLE);
        if (kind == AvnTgConfig.WALLPAPER_STATIC) {
            stopAnimation();
            loadStaticIfNeeded(cfg.getStaticWallpaperIndex());
            invalidate();
        } else {
            startAnimation();
        }
    }

    private void loadStaticIfNeeded(final int index) {
        if (loadedStaticIndex == index || loadingBitmap) {
            return;
        }
        loadingBitmap = true;
        final Context ctx = getContext().getApplicationContext();
        LOADER.execute(() -> {
            Bitmap bmp = null;
            try {
                AssetManager am = ctx.getAssets();
                String[] files = am.list(WALLPAPER_DIR);
                if (files != null && files.length > 0) {
                    Arrays.sort(files);
                    int idx = AvnTgLogic.clamp(index - 1, 0, files.length - 1);
                    try (InputStream is = am.open(WALLPAPER_DIR + "/" + files[idx])) {
                        BitmapFactory.Options opts = new BitmapFactory.Options();
                        opts.inPreferredConfig = Bitmap.Config.RGB_565;
                        bmp = BitmapFactory.decodeStream(is, null, opts);
                    }
                }
            } catch (Throwable ignored) {
            }
            final Bitmap finalBmp = bmp;
            post(() -> {
                loadingBitmap = false;
                if (finalBmp != null) {
                    if (cachedBitmap != null && cachedBitmap != finalBmp) {
                        cachedBitmap.recycle();
                    }
                    cachedBitmap = finalBmp;
                    loadedStaticIndex = index;
                    invalidate();
                }
            });
        });
    }

    private void startAnimation() {
        if (running) {
            return;
        }
        if (getWindowVisibility() != VISIBLE || !isAttachedToWindow()) {
            return;
        }
        running = true;
        removeCallbacks(frameTask);
        post(frameTask);
    }

    private void stopAnimation() {
        running = false;
        removeCallbacks(frameTask);
    }

    @Override
    protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        refreshFromConfig();
    }

    @Override
    protected void onDetachedFromWindow() {
        stopAnimation();
        super.onDetachedFromWindow();
    }

    @Override
    protected void onWindowVisibilityChanged(int visibility) {
        super.onWindowVisibilityChanged(visibility);
        if (visibility == VISIBLE) {
            refreshFromConfig();
        } else {
            stopAnimation();
        }
    }

    @Override
    protected void onDraw(Canvas canvas) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null) {
            return;
        }
        int w = getWidth();
        int h = getHeight();
        if (w <= 0 || h <= 0) {
            return;
        }
        canvas.drawColor(AvnTgTheme.COLOR_BG);

        int kind = cfg.getWallpaperKind();
        if (kind == AvnTgConfig.WALLPAPER_STATIC) {
            if (cachedBitmap != null && !cachedBitmap.isRecycled()) {
                int bw = cachedBitmap.getWidth();
                int bh = cachedBitmap.getHeight();
                float scale = Math.max((float) w / bw, (float) h / bh);
                int sw = Math.round(w / scale);
                int sh = Math.round(h / scale);
                int sx = Math.max(0, (bw - sw) / 2);
                int sy = Math.max(0, (bh - sh) / 2);
                srcRect.set(sx, sy, sx + sw, sy + sh);
                dstRect.set(0, 0, w, h);
                canvas.drawBitmap(cachedBitmap, srcRect, dstRect, null);
                canvas.drawRect(0, 0, w, h, scrimPaint);
            }
            return;
        }

        if (kind == AvnTgConfig.WALLPAPER_ANIMATED) {
            float scale = cfg.getAnimatedScalePercent() / 100f;
            float density = getResources().getDisplayMetrics().density;
            int animIdx = cfg.getAnimatedWallpaperIndex();
            if (animIdx == 1) {
                drawAmberMatrix(canvas, w, h, density * scale);
            } else if (animIdx == 2) {
                drawTerminalLogs(canvas, w, h, density * scale);
            } else if (animIdx == 3) {
                drawHexSignal(canvas, w, h, density * scale);
            } else {
                drawFloatingEmbers(canvas, w, h, density * scale);
            }
            canvas.drawRect(0, 0, w, h, animScrimPaint);
        }
    }

    private void ensureColumns(int count) {
        if (colOffsets.length == count) {
            return;
        }
        colOffsets = new float[count];
        colSpeeds = new float[count];
        for (int i = 0; i < count; i++) {
            colOffsets[i] = random.nextFloat() * 1200f;
            colSpeeds[i] = 1.6f + random.nextFloat() * 2.8f;
        }
    }

    private void drawAmberMatrix(Canvas canvas, int w, int h, float unit) {
        float textSize = Math.max(10f, 13f * unit);
        float colWidth = textSize * 1.15f;
        int cols = Math.max(1, (int) (w / colWidth));
        ensureColumns(cols);
        paint.setTextSize(textSize);
        for (int c = 0; c < cols; c++) {
            colOffsets[c] = (colOffsets[c] + colSpeeds[c]) % (h + textSize * 18f);
            float headY = colOffsets[c] - textSize * 4f;
            float x = c * colWidth + 4f;
            for (int row = 0; row < 12; row++) {
                float y = headY - row * textSize * 1.1f;
                if (y < -textSize || y > h + textSize) {
                    continue;
                }
                int alpha = Math.max(12, 105 - row * 8);
                paint.setColor(row == 0 ? 0xAAFFB266 : (alpha << 24) | 0x00FF6B00);
                int idx = Math.abs((c * 31 + row * 17 + (int) (phase * 4f)) % MATRIX_CHARS.length());
                canvas.drawText(MATRIX_CHARS, idx, idx + 1, x, y, paint);
            }
        }
    }

    private void drawTerminalLogs(Canvas canvas, int w, int h, float unit) {
        float textSize = Math.max(10f, 11.5f * unit);
        float lineH = textSize * 1.65f;
        paint.setTextSize(textSize);
        float scroll = (phase * 28f * unit) % (lineH * LOG_LINES.length);
        int rows = (int) (h / lineH) + LOG_LINES.length;
        for (int i = 0; i < rows; i++) {
            float y = i * lineH - scroll;
            if (y < -lineH || y > h + lineH) {
                continue;
            }
            int alpha = (i % 3 == 0) ? 0x48 : 0x26;
            paint.setColor((alpha << 24) | 0x00FF7A1A);
            canvas.drawText(LOG_LINES[i % LOG_LINES.length], 14f, y, paint);
        }
    }

    private void drawHexSignal(Canvas canvas, int w, int h, float unit) {
        float textSize = Math.max(10f, 12f * unit);
        paint.setTextSize(textSize);
        int rows = Math.max(1, (int) (h / (textSize * 2.2f)));
        for (int r = 0; r < rows; r++) {
            float y = (r + 1) * textSize * 2.2f;
            float wave = (float) Math.sin(phase * 1.8f + r * 0.6f);
            int alpha = 28 + (int) ((wave + 1f) * 26f);
            paint.setColor((alpha << 24) | 0x00FF6B00);
            int v = Math.abs((r * 997 + (int) (phase * 7f)) % 0xFFFF);
            String line = String.format("0x%04X  ::  %04X  ::  %04X", v, (v * 3) & 0xFFFF, (v ^ 0xA55A) & 0xFFFF);
            canvas.drawText(line, 18f + wave * 12f, y, paint);
        }
    }

    private void drawFloatingEmbers(Canvas canvas, int w, int h, float unit) {
        for (int i = 0; i < emberX.length; i++) {
            emberY[i] -= emberSpeed[i];
            if (emberY[i] < -0.05f) {
                emberY[i] = 1.05f;
                emberX[i] = random.nextFloat();
            }
            float x = (emberX[i] + (float) Math.sin(phase + i) * 0.015f) * w;
            float y = emberY[i] * h;
            float radius = (1.5f + (i % 4) * 0.9f) * unit;
            int alpha = 40 + (int) (Math.abs(Math.sin(phase * 1.5f + i)) * 120f);
            paint.setColor((alpha << 24) | 0x00FF6B00);
            canvas.drawCircle(x, y, radius, paint);
        }
    }
}

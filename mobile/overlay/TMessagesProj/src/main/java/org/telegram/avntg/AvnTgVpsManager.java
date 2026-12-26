package org.telegram.avntg;

import android.app.Activity;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Log;

import org.telegram.messenger.UserConfig;
import org.telegram.tgnet.ConnectionsManager;
import org.telegram.utils.proxy.ProxySettings;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.lang.ref.WeakReference;
import java.net.HttpURLConnection;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public final class AvnTgVpsManager {

    private static final String TAG = "AvnTgVps";

    public enum Status {
        DIRECT,
        STARTING,
        CONNECTED,
        RECONNECTING,
        ERROR
    }

    public interface PingCallback {
        void onResult(boolean ok, int pingMs, String message);
    }

    private static final AvnTgVpsManager INSTANCE = new AvnTgVpsManager();
    private final ExecutorService executor = Executors.newSingleThreadExecutor();
    private final Handler main = new Handler(Looper.getMainLooper());

    private Context appContext;
    private Process coreProcess;
    private File tempConfigFile;
    private int activeLocalPort;
    private boolean tunnelDesired;
    private boolean geoCheckStarted;
    private boolean isRussia;
    private String detectedCountry = "";
    private boolean dismissedThisSession;
    private boolean autoModalShownOnce;
    private long connectingSinceMs;
    private int lastPingMs = -1;
    private Status status = Status.DIRECT;
    private String statusDetail = "";
    private WeakReference<Activity> activityRef = new WeakReference<>(null);

    private final Runnable guardTick = new Runnable() {
        @Override
        public void run() {
            evaluateGuardNow();
            main.postDelayed(this, 1000L);
        }
    };

    private AvnTgVpsManager() {
    }

    public static AvnTgVpsManager get() {
        return INSTANCE;
    }

    public void init(Context context) {
        if (context == null || appContext != null) {
            return;
        }
        appContext = context.getApplicationContext();
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg != null) {
            int mode = cfg.getVpsMode();
            if (mode == AvnTgLogic.VPS_MODE_MANUAL && cfg.getVpsProfile().isValid()) {
                startTunnel();
            } else if (mode == AvnTgLogic.VPS_MODE_AUTO) {
                startGeoCheck();
            }
        }
        main.removeCallbacks(guardTick);
        main.postDelayed(guardTick, 1500L);
    }

    public void setCurrentActivity(Activity activity) {
        activityRef = new WeakReference<>(activity);
    }

    public void dismissAutoModalForSession() {
        dismissedThisSession = true;
    }

    public Status getStatus() {
        return status;
    }

    public String getDetectedCountry() {
        return detectedCountry;
    }

    public String getStatusBadgeText() {
        switch (status) {
            case CONNECTED:
                return lastPingMs > 0
                        ? "VPS: Подключено (" + lastPingMs + " ms)"
                        : "VPS: Подключено";
            case STARTING:
                return "VPS: Запуск...";
            case RECONNECTING:
                return "VPS: Переподключение...";
            case ERROR:
                return statusDetail.isEmpty() ? "VPS: Ошибка" : "VPS: " + statusDetail;
            case DIRECT:
            default:
                return "Сеть: Прямое";
        }
    }

    public void onConnectionStateChanged(int account, int state) {
        if (state == ConnectionsManager.ConnectionStateConnecting
                || state == ConnectionsManager.ConnectionStateUpdating
                || state == ConnectionsManager.ConnectionStateConnectingToProxy) {
            if (connectingSinceMs == 0L) {
                connectingSinceMs = SystemClock.elapsedRealtime();
            }
            if (tunnelDesired && status == Status.CONNECTED) {
                status = Status.RECONNECTING;
            }
        } else if (state == ConnectionsManager.ConnectionStateConnected) {
            connectingSinceMs = 0L;
            if (tunnelDesired && activeLocalPort > 0) {
                status = Status.CONNECTED;
            }
        }
        evaluateGuardNow();
    }

    public void evaluateGuardNow() {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (appContext == null || cfg == null) {
            return;
        }
        int mode = cfg.getVpsMode();
        boolean hasProfile = cfg.getVpsProfile().isValid();
        boolean timedOut = connectingSinceMs > 0L
                && (SystemClock.elapsedRealtime() - connectingSinceMs) >= cfg.getVpsTimeoutSec() * 1000L;

        AvnTgLogic.VpsGuardAction action = AvnTgLogic.evaluateVpsGuard(
                mode,
                hasProfile,
                tunnelDesired,
                isRussia,
                timedOut,
                cfg.isVpsAutoModal(),
                dismissedThisSession || autoModalShownOnce);

        switch (action) {
            case STOP_TUNNEL:
                stopTunnel(true);
                break;
            case START_TUNNEL:
                startTunnel();
                break;
            case SHOW_SETUP_MODAL:
                maybeShowAutoModal();
                break;
            case NONE:
            default:
                break;
        }
    }

    private void maybeShowAutoModal() {
        if (autoModalShownOnce || dismissedThisSession) {
            return;
        }
        Activity activity = activityRef.get();
        if (activity == null || activity.isFinishing()) {
            return;
        }
        autoModalShownOnce = true;
        main.post(() -> {
            if (!activity.isFinishing()) {
                AvnTgVpsModal.show(activity);
            }
        });
    }

    private void startGeoCheck() {
        if (geoCheckStarted) {
            return;
        }
        geoCheckStarted = true;
        executor.execute(() -> {
            String[] urls = new String[]{
                    "https://api.country.is/",
                    "https://ipwho.is/?fields=country_code"
            };
            for (String u : urls) {
                HttpURLConnection conn = null;
                try {
                    conn = (HttpURLConnection) new URL(u).openConnection();
                    conn.setConnectTimeout(4500);
                    conn.setReadTimeout(4500);
                    int code = conn.getResponseCode();
                    if (code >= 200 && code < 300) {
                        ByteArrayOutputStream out = new ByteArrayOutputStream();
                        byte[] buf = new byte[512];
                        int n;
                        try (InputStream is = conn.getInputStream()) {
                            while ((n = is.read(buf)) >= 0) {
                                out.write(buf, 0, n);
                            }
                        }
                        String body = new String(out.toByteArray(), StandardCharsets.UTF_8);
                        String cc = AvnTgLogic.parseCountryCodeFromGeoJson(body);
                        if (!cc.isEmpty()) {
                            main.post(() -> {
                                detectedCountry = cc;
                                isRussia = "RU".equals(cc);
                                Log.i(TAG, "geo country=" + cc);
                                evaluateGuardNow();
                            });
                            return;
                        }
                    }
                } catch (Throwable ignored) {
                } finally {
                    if (conn != null) {
                        conn.disconnect();
                    }
                }
            }
        });
    }

    private File findCoreBinary() {
        if (appContext == null) {
            return null;
        }
        File libBin = new File(appContext.getApplicationInfo().nativeLibraryDir, "libavntg_singbox.so");
        if (libBin.exists() && libBin.canExecute()) {
            return libBin;
        }
        return null;
    }

    public boolean isCoreAvailable() {
        return findCoreBinary() != null;
    }

    private static int findFreeLoopbackPort() {
        try (ServerSocket ss = new ServerSocket(0, 1, InetAddress.getByName("127.0.0.1"))) {
            return ss.getLocalPort();
        } catch (Throwable t) {
            return 0;
        }
    }

    public void startTunnel() {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (appContext == null || cfg == null) {
            return;
        }
        AvnTgLogic.VpsProfile profile = cfg.getVpsProfile();
        if (!profile.isValid()) {
            status = Status.ERROR;
            statusDetail = "Профиль пуст";
            return;
        }
        tunnelDesired = true;
        status = Status.STARTING;
        statusDetail = "";

        executor.execute(() -> {
            stopCoreLocked();
            File bin = findCoreBinary();
            if (bin == null) {
                main.post(() -> {
                    status = Status.ERROR;
                    statusDetail = "Ядро sing-box отсутствует";
                });
                return;
            }
            int port = findFreeLoopbackPort();
            if (port <= 0) {
                main.post(() -> {
                    status = Status.ERROR;
                    statusDetail = "Нет свободного локального порта";
                });
                return;
            }
            try {
                File dir = appContext.getNoBackupFilesDir();
                File cfgFile = new File(dir, "avntg_singbox.json");
                String json = AvnTgLogic.buildSingBoxClientConfigJson(profile, port);
                try (FileOutputStream fos = new FileOutputStream(cfgFile)) {
                    fos.write(json.getBytes(StandardCharsets.UTF_8));
                }
                cfgFile.setReadable(false, false);
                cfgFile.setReadable(true, true);
                cfgFile.setWritable(false, false);
                cfgFile.setWritable(true, true);
                tempConfigFile = cfgFile;

                Log.i(TAG, "starting tunnel host=" + AvnTgLogic.maskSensitive(profile.host)
                        + " uuid=" + AvnTgLogic.maskSensitive(profile.uuid)
                        + " port=" + port);

                ProcessBuilder pb = new ProcessBuilder(bin.getAbsolutePath(), "run", "-c", cfgFile.getAbsolutePath());
                pb.redirectErrorStream(true);
                File devNull = new File("/dev/null");
                if (devNull.exists()) {
                    pb.redirectOutput(devNull);
                }
                Process proc = pb.start();
                coreProcess = proc;

                boolean ready = false;
                long deadline = SystemClock.elapsedRealtime() + 4500L;
                while (SystemClock.elapsedRealtime() < deadline) {
                    if (!proc.isAlive()) {
                        break;
                    }
                    try (Socket s = new Socket()) {
                        s.connect(new InetSocketAddress("127.0.0.1", port), 250);
                        ready = true;
                        break;
                    } catch (Throwable ignored) {
                        try {
                            Thread.sleep(150L);
                        } catch (InterruptedException ie) {
                            break;
                        }
                    }
                }

                if (!ready) {
                    stopCoreLocked();
                    main.post(() -> {
                        status = Status.ERROR;
                        statusDetail = "Туннель не поднялся";
                    });
                    return;
                }

                activeLocalPort = port;
                int ping = measureTcpPing(profile.host, profile.port, 3500);
                main.post(() -> {
                    lastPingMs = ping;
                    status = Status.CONNECTED;
                    ProxySettings proxy = ProxySettings.builder()
                            .setType(ProxySettings.Type.SOCKS5)
                            .setAddress("127.0.0.1")
                            .setPort(port)
                            .build();
                    ConnectionsManager.setProxySettings(true, proxy);
                    restartActiveConnections();
                });
            } catch (Throwable t) {
                stopCoreLocked();
                main.post(() -> {
                    status = Status.ERROR;
                    statusDetail = "Ошибка запуска";
                });
            }
        });
    }

    public void stopTunnel(boolean resetProxy) {
        tunnelDesired = false;
        executor.execute(() -> {
            stopCoreLocked();
            main.post(() -> {
                activeLocalPort = 0;
                lastPingMs = -1;
                status = Status.DIRECT;
                statusDetail = "";
                if (resetProxy) {
                    ConnectionsManager.setProxySettings(false, ProxySettings.EMPTY);
                    restartActiveConnections();
                }
            });
        });
    }

    private void stopCoreLocked() {
        Process p = coreProcess;
        coreProcess = null;
        if (p != null) {
            try {
                p.destroy();
                p.destroyForcibly();
            } catch (Throwable ignored) {
            }
        }
        if (tempConfigFile != null) {
            try {
                tempConfigFile.delete();
            } catch (Throwable ignored) {
            }
            tempConfigFile = null;
        }
    }

    private void restartActiveConnections() {
        for (int a = 0; a < UserConfig.MAX_ACCOUNT_COUNT; a++) {
            try {
                if (UserConfig.getInstance(a).isClientActivated()) {
                    ConnectionsManager.getInstance(a).checkConnection();
                }
            } catch (Throwable ignored) {
            }
        }
    }

    private static int measureTcpPing(String host, int port, int timeoutMs) {
        long t0 = SystemClock.elapsedRealtime();
        try (Socket s = new Socket()) {
            s.connect(new InetSocketAddress(host, port), timeoutMs);
            return (int) Math.max(1L, SystemClock.elapsedRealtime() - t0);
        } catch (Throwable t) {
            return -1;
        }
    }

    public void testProfile(AvnTgLogic.VpsProfile profile, PingCallback callback) {
        if (profile == null || !profile.isValid()) {
            callback.onResult(false, -1, "Заполните все обязательные поля VPS");
            return;
        }
        executor.execute(() -> {
            long t0 = SystemClock.elapsedRealtime();
            try (Socket s = new Socket()) {
                s.connect(new InetSocketAddress(profile.host, profile.port), 5000);
                int ms = (int) Math.max(1L, SystemClock.elapsedRealtime() - t0);
                main.post(() -> callback.onResult(true, ms, "Доступен (" + ms + " ms)"));
            } catch (java.net.SocketTimeoutException e) {
                main.post(() -> callback.onResult(false, -1, "Таймаут подключения к VPS"));
            } catch (java.net.UnknownHostException e) {
                main.post(() -> callback.onResult(false, -1, "Адрес VPS не найден (DNS)"));
            } catch (java.net.ConnectException e) {
                main.post(() -> callback.onResult(false, -1, "Порт VPS недоступен (Connection refused)"));
            } catch (Throwable t) {
                main.post(() -> callback.onResult(false, -1, "Ошибка подключения к VPS"));
            }
        });
    }
}

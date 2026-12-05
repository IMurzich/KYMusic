package org.kde.kymusic;

import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.os.IBinder;
import android.os.PowerManager;
import android.util.Log;

public class KYMusicPlaybackService extends Service {
    private static final String TAG = "KYMusicPlaybackService";
    private static KYMusicPlaybackService sInstance = null;
    private static PowerManager.WakeLock sWakeLock = null;

    public static KYMusicPlaybackService getInstance() {
        return sInstance;
    }

    public static void acquireWakeLock() {
        try {
            if (sInstance != null && (sWakeLock == null || !sWakeLock.isHeld())) {
                PowerManager pm = (PowerManager) sInstance.getSystemService(Context.POWER_SERVICE);
                if (pm != null) {
                    sWakeLock = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "KYMusic:PlaybackWakeLock");
                    sWakeLock.acquire();
                    Log.i(TAG, "WakeLock acquired");
                }
            }
        } catch (Exception e) {
            Log.e(TAG, "Failed to acquire WakeLock", e);
        }
    }

    public static void releaseWakeLock() {
        try {
            if (sWakeLock != null && sWakeLock.isHeld()) {
                sWakeLock.release();
                sWakeLock = null;
                Log.i(TAG, "WakeLock released");
            }
        } catch (Exception e) {
            Log.e(TAG, "Failed to release WakeLock", e);
        }
    }

    @Override
    public void onCreate() {
        super.onCreate();
        sInstance = this;
        Log.i(TAG, "KYMusicPlaybackService created");
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        return START_NOT_STICKY;
    }

    @Override
    public void onDestroy() {
        releaseWakeLock();
        sInstance = null;
        super.onDestroy();
        Log.i(TAG, "KYMusicPlaybackService destroyed");
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}

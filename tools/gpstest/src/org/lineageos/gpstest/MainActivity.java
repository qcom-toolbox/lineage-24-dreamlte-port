package org.lineageos.gpstest;

import android.Manifest;
import android.app.Activity;
import android.content.pm.PackageManager;
import android.graphics.Typeface;
import android.location.GnssStatus;
import android.location.Location;
import android.location.LocationListener;
import android.location.LocationManager;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Log;
import android.view.WindowManager;
import android.widget.ScrollView;
import android.widget.TextView;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Locale;

/** Minimal GNSS tester: satellites in view/used, signal strength, fix, TTFF. */
public class MainActivity extends Activity implements LocationListener {
    private static final String TAG = "GpsTest";

    private LocationManager lm;
    private TextView text;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private long startMs;
    private int ttffMs = -1;
    private int inView, used;
    private String constellations = "";
    private String topSignals = "";
    private Location last;
    private boolean started;

    private final GnssStatus.Callback gnss = new GnssStatus.Callback() {
        @Override public void onStarted() { Log.i(TAG, "engine started"); }
        @Override public void onStopped() { Log.i(TAG, "engine stopped"); }
        @Override public void onFirstFix(int ttff) {
            ttffMs = ttff;
            Log.i(TAG, "first fix ttff_ms=" + ttff);
            render();
        }
        @Override public void onSatelliteStatusChanged(GnssStatus s) {
            int n = s.getSatelliteCount(), u = 0;
            int[] perConst = new int[8];
            List<Float> cn0 = new ArrayList<>();
            for (int i = 0; i < n; i++) {
                if (s.usedInFix(i)) u++;
                int c = s.getConstellationType(i);
                if (c >= 0 && c < perConst.length) perConst[c]++;
                cn0.add(s.getCn0DbHz(i));
            }
            Collections.sort(cn0, Collections.reverseOrder());
            StringBuilder sb = new StringBuilder();
            for (int i = 0; i < Math.min(8, cn0.size()); i++) {
                sb.append(String.format(Locale.US, "%.0f ", cn0.get(i)));
            }
            String[] names = {"?", "GPS", "SBAS", "GLONASS", "QZSS", "BeiDou", "Galileo", "IRNSS"};
            StringBuilder cs = new StringBuilder();
            for (int c = 0; c < perConst.length; c++) {
                if (perConst[c] > 0) cs.append(names[c]).append(':').append(perConst[c]).append(' ');
            }
            inView = n;
            used = u;
            topSignals = sb.toString().trim();
            constellations = cs.toString().trim();
            Log.i(TAG, "sv inview=" + n + " used=" + u + " cn0=[" + topSignals + "] " + constellations);
            render();
        }
    };

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        text = new TextView(this);
        text.setTypeface(Typeface.MONOSPACE);
        text.setTextSize(18);
        text.setPadding(40, 120, 40, 40);
        ScrollView sv = new ScrollView(this);
        sv.addView(text);
        setContentView(sv);
        lm = getSystemService(LocationManager.class);
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)
                != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[] {Manifest.permission.ACCESS_FINE_LOCATION}, 1);
            text.setText("Waiting for location permission...");
            return;
        }
        start();
    }

    @Override
    public void onRequestPermissionsResult(int code, String[] p, int[] r) {
        if (r.length > 0 && r[0] == PackageManager.PERMISSION_GRANTED) start();
        else text.setText("Location permission denied.");
    }

    private void start() {
        if (started) return;
        started = true;
        startMs = SystemClock.elapsedRealtime();
        ttffMs = -1;
        lm.registerGnssStatusCallback(getMainExecutor(), gnss);
        lm.requestLocationUpdates(LocationManager.GPS_PROVIDER, 1000, 0, this, Looper.getMainLooper());
        Log.i(TAG, "requested GPS updates, enabled=" + lm.isProviderEnabled(LocationManager.GPS_PROVIDER));
        tick.run();
    }

    private final Runnable tick = new Runnable() {
        @Override public void run() {
            render();
            handler.postDelayed(this, 1000);
        }
    };

    @Override
    protected void onPause() {
        super.onPause();
        if (!started) return;
        started = false;
        handler.removeCallbacks(tick);
        lm.unregisterGnssStatusCallback(gnss);
        lm.removeUpdates(this);
        Log.i(TAG, "stopped");
    }

    @Override
    public void onLocationChanged(Location l) {
        last = l;
        Log.i(TAG, String.format(Locale.US, "fix lat=%.6f lon=%.6f acc=%.1fm alt=%.0fm",
                l.getLatitude(), l.getLongitude(), l.getAccuracy(), l.getAltitude()));
        render();
    }

    @Override public void onProviderDisabled(String p) { Log.w(TAG, "provider disabled " + p); render(); }
    @Override public void onProviderEnabled(String p) { render(); }

    private void render() {
        long secs = (SystemClock.elapsedRealtime() - startMs) / 1000;
        StringBuilder sb = new StringBuilder();
        boolean on = lm.isProviderEnabled(LocationManager.GPS_PROVIDER);
        sb.append("GPS TEST\n\n");
        sb.append("Location setting: ").append(on ? "on" : "OFF - enable it").append('\n');
        sb.append("Running for:      ").append(secs).append(" s\n\n");
        sb.append("Status: ").append(last != null ? "FIX" : (inView > 0 ? "searching (satellites seen)" : "searching")).append("\n\n");
        sb.append("Satellites in view: ").append(inView).append('\n');
        sb.append("Used in fix:        ").append(used).append('\n');
        sb.append("Systems: ").append(constellations.isEmpty() ? "-" : constellations).append('\n');
        sb.append("Best signals (dB-Hz):\n  ").append(topSignals.isEmpty() ? "-" : topSignals).append("\n\n");
        sb.append("Time to first fix: ").append(ttffMs >= 0 ? (ttffMs / 1000.0) + " s" : "-").append("\n\n");
        if (last != null) {
            sb.append(String.format(Locale.US,
                    "Lat:      %.6f\nLon:      %.6f\nAccuracy: %.1f m\nAltitude: %.0f m\nSpeed:    %.1f m/s\nFix age:  %d s\n",
                    last.getLatitude(), last.getLongitude(), last.getAccuracy(), last.getAltitude(),
                    last.getSpeed(),
                    (SystemClock.elapsedRealtimeNanos() - last.getElapsedRealtimeNanos()) / 1000000000L));
        } else {
            sb.append("No fix yet. Go outside or near a window;\nfirst fix can take 1-5 minutes.\n");
        }
        sb.append("\nSignal guide: >30 good, 20-30 ok, <20 weak");
        text.setText(sb.toString());
    }
}

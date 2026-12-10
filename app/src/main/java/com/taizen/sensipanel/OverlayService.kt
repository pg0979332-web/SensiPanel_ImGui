package com.taizen.sensipanel

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.Service
import android.content.Intent
import android.content.pm.ServiceInfo
import android.content.res.Configuration
import android.graphics.PixelFormat
import android.graphics.drawable.GradientDrawable
import android.os.Build
import android.os.IBinder
import android.provider.Settings
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.WindowManager
import android.widget.FrameLayout
import kotlin.math.abs

class OverlayService : Service() {

    companion object {
        @Volatile var running = false
    }

    private var ready = false
    private lateinit var wm: WindowManager
    private lateinit var panel: PanelSurface
    private lateinit var icon: FrameLayout
    private lateinit var panelLp: WindowManager.LayoutParams
    private lateinit var iconLp: WindowManager.LayoutParams
    private var shown = false

    override fun onBind(intent: Intent?): IBinder? = null
    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int = START_NOT_STICKY

    override fun onCreate() {
        super.onCreate()
        startFg()
        if (!Settings.canDrawOverlays(this)) { stopSelf(); return }
        running = true
        wm = getSystemService(WINDOW_SERVICE) as WindowManager
        Native.nativeInit(assets, resources.displayMetrics.density)

        panel = PanelSurface(this, { a ->
            if (a == 1) hidePanel() else if (a == 2) stopSelf()
        }, { dx, dy ->
            panelLp.x += dx.toInt()
            panelLp.y += dy.toInt()
            if (shown) wm.updateViewLayout(panel, panelLp)
        })
        val (w, h) = panelSize()
        panelLp = baseLp(w, h).apply { x = dp(8); y = dp(8) }
        buildIcon()
        wm.addView(icon, iconLp)
        showPanel()
        ready = true
    }

    private fun startFg() {
        val nm = getSystemService(NotificationManager::class.java)
        nm.createNotificationChannel(NotificationChannel("ov", "Overlay", NotificationManager.IMPORTANCE_LOW))
        val n = Notification.Builder(this, "ov")
            .setContentTitle("Sensi Panel Demo running")
            .setContentText("Tap the floating icon to open the panel")
            .setSmallIcon(R.drawable.ic_logo)
            .setOngoing(true)
            .build()
        if (Build.VERSION.SDK_INT >= 34) startForeground(1, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE)
        else startForeground(1, n)
    }

    private fun baseLp(w: Int, h: Int) = WindowManager.LayoutParams(
        w, h,
        WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY,
        WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE or
            WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL or
            WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN,
        PixelFormat.TRANSLUCENT
    ).apply { gravity = Gravity.TOP or Gravity.START }

    /** Big panel: up to 860x440dp, never larger than the screen. */
    private fun panelSize(): Pair<Int, Int> {
        val m = resources.displayMetrics
        return Pair(
            minOf(dp(860), m.widthPixels - dp(16)),
            minOf(dp(440), m.heightPixels - dp(16))
        )
    }

    private fun buildIcon() {
        icon = FrameLayout(this).apply {
            background = GradientDrawable().apply {
                setColor(0xFF140709.toInt()); cornerRadius = dp(26).toFloat(); setStroke(dp(1), Col.RED)
            }
        }
        icon.addView(CrosshairView(this), FrameLayout.LayoutParams(dp(34), dp(34), Gravity.CENTER))
        iconLp = baseLp(dp(52), dp(52)).apply { x = dp(6); y = dp(140) }
        icon.setOnTouchListener(object : View.OnTouchListener {
            var sx = 0f; var sy = 0f; var ox = 0; var oy = 0; var moved = false
            override fun onTouch(v: View, e: MotionEvent): Boolean {
                when (e.actionMasked) {
                    MotionEvent.ACTION_DOWN -> { sx = e.rawX; sy = e.rawY; ox = iconLp.x; oy = iconLp.y; moved = false }
                    MotionEvent.ACTION_MOVE -> {
                        val dx = e.rawX - sx
                        val dy = e.rawY - sy
                        if (abs(dx) > 10 || abs(dy) > 10) moved = true
                        if (moved) { iconLp.x = ox + dx.toInt(); iconLp.y = oy + dy.toInt(); wm.updateViewLayout(icon, iconLp) }
                    }
                    MotionEvent.ACTION_UP -> if (!moved) { if (shown) hidePanel() else showPanel() }
                }
                return true
            }
        })
    }

    private fun showPanel() { if (!shown) { wm.addView(panel, panelLp); shown = true } }
    private fun hidePanel() { if (shown) { wm.removeView(panel); shown = false } }

    override fun onConfigurationChanged(newConfig: Configuration) {
        super.onConfigurationChanged(newConfig)
        if (!ready) return
        val (w, h) = panelSize()
        panelLp.width = w; panelLp.height = h
        if (shown) wm.updateViewLayout(panel, panelLp)
    }

    override fun onDestroy() {
        running = false
        if (ready) {
            hidePanel()
            try { wm.removeView(icon) } catch (_: Exception) {}
        }
        super.onDestroy()
    }
}

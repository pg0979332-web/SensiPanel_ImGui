package com.taizen.sensipanel

import android.Manifest
import android.app.Activity
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.provider.Settings
import android.view.Gravity
import android.view.ViewGroup
import android.widget.Button
import android.widget.LinearLayout
import android.widget.TextView
import android.widget.Toast

class MainActivity : Activity() {
    private lateinit var status: TextView
    private lateinit var btn: Button

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setPadding(dp(24), dp(24), dp(24), dp(24))
            setBackgroundColor(Col.BG)
        }
        root.addView(CrosshairView(this), LinearLayout.LayoutParams(dp(72), dp(72)))
        root.addView(TextView(this).apply {
            text = "SENSICHAK4 Panel"; textSize = 24f; setTextColor(Col.TEXT)
            gravity = Gravity.CENTER; setPadding(0, dp(16), 0, dp(6))
        })
        root.addView(TextView(this).apply {
            text = "Dear ImGui floating panel. UI demo only: every switch is just an on/off value, nothing is hacked or modified in any game."
            textSize = 14f; setTextColor(Col.DIM); gravity = Gravity.CENTER; setPadding(0, 0, 0, dp(20))
        })
        status = TextView(this).apply {
            textSize = 15f; setTextColor(Col.RED); gravity = Gravity.CENTER; setPadding(0, 0, 0, dp(12))
        }
        root.addView(status)
        btn = Button(this)
        root.addView(btn, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(54)))
        setContentView(root)

        btn.setOnClickListener {
            if (!Settings.canDrawOverlays(this)) {
                startActivity(Intent(Settings.ACTION_MANAGE_OVERLAY_PERMISSION, Uri.parse("package:$packageName")))
                Toast.makeText(this, "Allow 'Display over other apps', then come back", Toast.LENGTH_LONG).show()
                return@setOnClickListener
            }
            if (OverlayService.running) stopService(Intent(this, OverlayService::class.java))
            else startForegroundService(Intent(this, OverlayService::class.java))
            btn.postDelayed({ refresh() }, 450)
        }
        if (Build.VERSION.SDK_INT >= 33) requestPermissions(arrayOf(Manifest.permission.POST_NOTIFICATIONS), 1)
    }

    override fun onResume() { super.onResume(); refresh() }

    private fun refresh() {
        status.text = when {
            !Settings.canDrawOverlays(this) -> "Overlay permission needed"
            OverlayService.running -> "Overlay running"
            else -> "Ready"
        }
        btn.text = when {
            !Settings.canDrawOverlays(this) -> "Grant overlay permission"
            OverlayService.running -> "Stop overlay"
            else -> "Start overlay"
        }
    }
}

package com.taizen.sensipanel

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.view.View

object Col {
    val BG = 0xFF0C0C10.toInt()
    val RED = 0xFFE5262B.toInt()
    val TEXT = 0xFFE9E9EE.toInt()
    val DIM = 0xFF8D8D99.toInt()
}

fun Context.dp(v: Int): Int = (v * resources.displayMetrics.density + 0.5f).toInt()

class CrosshairView(c: Context) : View(c) {
    private val p = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeCap = Paint.Cap.ROUND
        color = Col.RED
    }

    override fun onDraw(cv: Canvas) {
        val w = width.toFloat()
        val cx = w / 2f
        val cy = height / 2f
        val r = minOf(w, height.toFloat()) * 0.28f
        p.style = Paint.Style.STROKE
        p.strokeWidth = w * 0.07f
        cv.drawCircle(cx, cy, r, p)
        cv.drawLine(cx, cy - r * 1.55f, cx, cy - r * 0.6f, p)
        cv.drawLine(cx, cy + r * 0.6f, cx, cy + r * 1.55f, p)
        cv.drawLine(cx - r * 1.55f, cy, cx - r * 0.6f, cy, p)
        cv.drawLine(cx + r * 0.6f, cy, cx + r * 1.55f, cy, p)
        p.style = Paint.Style.FILL
        cv.drawCircle(cx, cy, w * 0.04f, p)
    }
}

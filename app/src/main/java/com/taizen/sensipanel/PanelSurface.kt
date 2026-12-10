package com.taizen.sensipanel

import android.content.Context
import android.graphics.PixelFormat
import android.opengl.GLSurfaceView
import android.os.Handler
import android.os.Looper
import android.view.MotionEvent
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

/** Transparent GL surface that hosts the Dear ImGui panel. */
class PanelSurface(
    ctx: Context,
    private val onAction: (Int) -> Unit,   // 1 = hide panel, 2 = close overlay
    private val onDrag: (Float, Float) -> Unit
) : GLSurfaceView(ctx) {

    private val main = Handler(Looper.getMainLooper())
    private val density = ctx.resources.displayMetrics.density
    private var dragging = false
    private var lx = 0f
    private var ly = 0f

    init {
        setEGLContextClientVersion(3)
        setEGLConfigChooser(8, 8, 8, 8, 0, 0)
        holder.setFormat(PixelFormat.TRANSLUCENT)
        setZOrderOnTop(true)
        setRenderer(object : Renderer {
            override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) = Native.nativeSurfaceCreated()
            override fun onSurfaceChanged(gl: GL10?, w: Int, h: Int) = Native.nativeResize(w, h)
            override fun onDrawFrame(gl: GL10?) {
                Native.nativeFrame()
                val a = Native.nativePollAction()
                if (a != 0) main.post { onAction(a) }
            }
        })
        renderMode = RENDERMODE_CONTINUOUSLY
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        val act = e.actionMasked
        if (act == MotionEvent.ACTION_DOWN) {
            // header strip (left of the hide button) drags the whole window
            dragging = e.y < 60f * density && e.x < width - 84f * density
            lx = e.rawX; ly = e.rawY
        }
        if (dragging) {
            if (act == MotionEvent.ACTION_MOVE) {
                onDrag(e.rawX - lx, e.rawY - ly)
                lx = e.rawX; ly = e.rawY
            } else if (act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_CANCEL) {
                dragging = false
            }
            return true
        }
        if (act == MotionEvent.ACTION_DOWN || act == MotionEvent.ACTION_MOVE ||
            act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_CANCEL) {
            val x = e.x
            val y = e.y
            queueEvent { Native.nativeTouch(act, x, y) }
        }
        return true
    }
}

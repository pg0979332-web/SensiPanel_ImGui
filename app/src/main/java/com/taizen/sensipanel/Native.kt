package com.taizen.sensipanel

import android.content.res.AssetManager

object Native {
    init { System.loadLibrary("sensipanel") }

    @JvmStatic external fun nativeInit(assets: AssetManager, density: Float)
    @JvmStatic external fun nativeSurfaceCreated()
    @JvmStatic external fun nativeResize(w: Int, h: Int)
    @JvmStatic external fun nativeFrame()
    @JvmStatic external fun nativeTouch(action: Int, x: Float, y: Float)
    @JvmStatic external fun nativePollAction(): Int
}

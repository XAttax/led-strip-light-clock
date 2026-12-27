package io.github.xattax.ledclock.ui

import android.graphics.Bitmap
import io.github.xattax.ledclock.model.Geometry
import io.github.xattax.ledclock.model.Painter.Companion.noise
import kotlin.math.abs
import kotlin.math.exp
import kotlin.math.min

/** The oak worktop that holds the clock: glued staves, already darkened around the boxes. */
class Wood private constructor(val unlit: Bitmap, val lit: Bitmap) {
    companion object {
        const val LEFT = -.72f
        const val TOP = -.72f
        const val RIGHT = 7.72f
        const val BOTTOM = 2.56f
        private const val DETAIL = 128  // pixels per box

        /** Takes a moment the first time: not for the main thread. */
        val oak: Wood by lazy {
            val width = ((RIGHT - LEFT) * DETAIL).toInt()
            val height = ((BOTTOM - TOP) * DETAIL).toInt()
            val pixels = IntArray(width * height)
            for (py in 0 until height) {
                val y = TOP + (py + .5f) / DETAIL
                for (px in 0 until width) pixels[py * width + px] = colorAt(LEFT + (px + .5f) / DETAIL, y)
            }
            fun picture() = Bitmap.createBitmap(pixels, width, height, Bitmap.Config.ARGB_8888)
            val unlit = picture()
            for (i in pixels.indices) pixels[i] = varnished(pixels[i])
            Wood(unlit, picture())
        }

        /** Coloured light bounces off the varnish more than off the oak: blue light looks blue on it, not green. */
        private fun varnished(color: Int): Int {
            val r = color shr 16 and 255
            val g = color shr 8 and 255
            val b = color and 255
            val gray = (r + g + b) / 3
            fun channel(v: Int) = ((gray + (v - gray) * .07f) * 1.12f).toInt().coerceIn(0, 255)
            return (255 shl 24) or (channel(r) shl 16) or (channel(g) shl 8) or channel(b)
        }

        private const val STAVE = .31f

        private fun colorAt(x: Float, y: Float): Int {
            val row = ((y - TOP) / STAVE).toInt()
            val acrossStave = (y - TOP) / STAVE - row

            // Boards of uneven lengths, end to end along each stave.
            var end = LEFT - 3 * random(row, 1)
            var board = 0
            var start = end
            while (end < x) {
                start = end
                board++
                end += 1.5f + 2.2f * random(row, board + 10)
            }
            val seed = 40 * random(row, board + 90)
            val tone = .82f + .3f * random(row, board + 50)
            val warmth = random(row, board + 130) - .5f

            val bend = noise(x * .7f + seed, y * 1.5f + seed) * 1.6f
            val rings = noise(x * .35f + seed, (y * 7 + bend) + seed)
            val fibres = noise(x * 5f + seed, y * 70 + seed)
            val pores = noise(x * 14f + seed, y * 110)
            var light = tone * (.8f + .26f * rings + .1f * fibres - if (pores > .8f) .1f else 0f)

            val seam = min(min(acrossStave, 1 - acrossStave) * STAVE, min(x - start, end - x))
            light *= 1 - .22f * exp(-seam / .007f)
            light *= 1 - .5f * exp(-distanceToWalls(x, y) / .09f)

            fun channel(v: Float) = (v * light * 255).toInt().coerceIn(0, 255)
            return (255 shl 24) or (channel(.80f + .05f * warmth) shl 16) or (channel(.62f) shl 8) or channel(.44f - .06f * warmth)
        }

        private fun distanceToWalls(x: Float, y: Float): Float {
            val columns = Geometry.COLUMNS.toFloat()
            val rows = Geometry.ROWS.toFloat()
            if (x in 0f..columns && y in 0f..rows) return min(abs(x - Math.round(x)), abs(y - Math.round(y)))
            val dx = maxOf(-x, x - columns, 0f)
            val dy = maxOf(-y, y - rows, 0f)
            return kotlin.math.hypot(dx, dy)
        }

        private fun random(a: Int, b: Int) = noise(a * 17f + b * 3f, b * 29f + a * 5f)
    }
}

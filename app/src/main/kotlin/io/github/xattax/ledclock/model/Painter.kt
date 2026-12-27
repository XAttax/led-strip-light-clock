package io.github.xattax.ledclock.model

import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.floor
import kotlin.math.min
import kotlin.math.pow
import kotlin.math.sin

/**
 * The effects of the firmware (Painter.cpp), for the thumbnails of the scenes and the demo mode.
 * The real clock is never drawn with this: it sends its own image. PainterTest checks that both agree.
 */
class Painter(private val layer: Layer) {
    private val count = layer.colors.size
    private val palette = FloatArray(count * 3) { linear(layer.colors[it / 3].run { intArrayOf(r, g, b)[it % 3] }) }
    private val pace = (layer.speed / 50f).pow(1.5f)
    private val directionX = cos(layer.angle * PI.toFloat() / 180)
    private val directionY = sin(layer.angle * PI.toFloat() / 180)
    private val start = min(Geometry.COLUMNS * directionX, 0f) + min(Geometry.ROWS * directionY, 0f)
    private val length = abs(Geometry.COLUMNS * directionX) + abs(Geometry.ROWS * directionY)
    private val drift = FloatArray(4)
    private val color = FloatArray(3)
    private var phase = 0.0

    fun advance(seconds: Float) {
        phase += seconds.toDouble() * pace
        val speeds = SPEEDS[layer.effect] ?: return
        for (i in 0..3) drift[i] = (phase * speeds[i] % 256).toFloat()
    }

    /** Linear light in a shared array, valid until the next call. */
    fun at(x: Float, y: Float, element: Int, elements: Int, seed: Int): FloatArray {
        when (layer.effect) {
            "gradient" -> {
                val along = (x * directionX + y * directionY - start) / length
                val swell = if (pace == 0f) 0f else (noise(x * .35f + drift[1], y * .35f + drift[2]) - .5f) * .5f
                fromPalette(along + swell, 1f)
            }
            "waves" -> {
                val a = noise(x * .55f - drift[0], y * .5f + drift[1])
                val b = noise(x * .9f + drift[2] + 40, y * .8f - drift[3] + 90)
                val height = smooth(.18f, .82f, a * .62f + b * .38f)
                fromPalette(height, .6f + .4f * height)
            }
            "aurora" -> {
                val hue = noise(x * .33f - drift[2], drift[3] + y * .25f + 30)
                val curtain = noise(x * .85f + drift[0], drift[1] + y * .2f)
                fromPalette(smooth(.15f, .85f, hue), .38f + .62f * smooth(.2f, .75f, curtain) * (1 - .18f * y))
            }
            "embers" -> {
                val a = noise(x * 1.5f + drift[2], y * 1.2f + drift[0])
                val b = noise(x * 3.1f + 70, y * 2.3f + drift[1])
                val heat = smooth(.15f, .9f, a * .6f + b * .25f + y * .12f)
                fromPalette(heat, .42f + .58f * heat)
            }
            "candle" -> {
                val breath = noise(drift[0] - x * .12f, y * .3f)
                val flicker = noise(drift[1] - x * .2f, 50 + y * .3f)
                val gust = smooth(.72f, .95f, noise(drift[2], 120f))
                val flame = breath * .6f + flicker * (.25f + .3f * gust)
                fromPalette(flame, .62f + .38f * flame - .12f * gust * flicker)
            }
            "twinkle" -> {
                val base = element % maxOf(1, count - 1)
                val spark = smooth(.86f, .98f, noise(drift[0] * 4 + lattice(seed, 7) * 256, seed * .37f))
                val shimmer = .72f + .28f * noise(x * .6f + drift[1] * 6, y + 20)
                for (c in 0..2) {
                    color[c] = palette[base * 3 + c] * shimmer * (1 - spark) + palette[(count - 1) * 3 + c] * spark
                }
            }
            else -> {
                val index = if (count >= elements) element else element * count / elements
                for (c in 0..2) color[c] = palette[index * 3 + c]
            }
        }
        return color
    }

    private fun fromPalette(position: Float, light: Float) {
        val scaled = position.coerceIn(0f, 1f) * (count - 1)
        val index = min(scaled.toInt(), count - 1)
        val next = min(index + 1, count - 1)
        val t = scaled - index
        for (c in 0..2) color[c] = (palette[index * 3 + c] * (1 - t) + palette[next * 3 + c] * t) * light
    }

    companion object {
        /** In the order of the menu. */
        val EFFECTS = listOf("paint", "gradient", "waves", "aurora", "embers", "candle", "twinkle")

        private val SPEEDS = mapOf(
            "gradient" to doubleArrayOf(.025, .11, .07, .0),
            "waves" to doubleArrayOf(.22, .13, .31, .09),
            "aurora" to doubleArrayOf(.16, .11, .07, .05),
            "embers" to doubleArrayOf(.55, .9, .21, .0),
            "candle" to doubleArrayOf(1.7, 4.3, .35, .0),
            "twinkle" to doubleArrayOf(.13, .05, .0, .0),
        )

        fun linear(v: Int): Float = (v / 255f).let { if (it <= .04045f) it / 12.92f else ((it + .055f) / 1.055f).pow(2.4f) }

        private val SRGB = FloatArray(1025) { i ->
            val v = i / 1024f
            if (v <= .0031308f) v * 12.92f else 1.055f * v.pow(1 / 2.4f) - .055f
        }

        private val LINEAR = FloatArray(1025) { i ->
            val v = i / 1024f
            if (v <= .04045f) v / 12.92f else ((v + .055f) / 1.055f).pow(2.4f)
        }

        fun srgb(v: Float) = SRGB[(v.coerceIn(0f, 1f) * 1024 + .5f).toInt()]
        fun linear(v: Float) = LINEAR[(v.coerceIn(0f, 1f) * 1024 + .5f).toInt()]

        private fun smooth(from: Float, to: Float, v: Float): Float {
            val t = ((v - from) / (to - from)).coerceIn(0f, 1f)
            return t * t * (3 - 2 * t)
        }

        fun lattice(x: Int, y: Int): Float {
            var h = (x and 255) * 374761393 + (y and 255) * 668265263
            h = (h xor (h ushr 13)) * 1274126177
            return ((h xor (h ushr 16)) and 0xffff) / 65535f
        }

        /** Smooth noise from 0 to 1, repeating every 256. */
        fun noise(x: Float, y: Float): Float {
            val fx = floor(x)
            val fy = floor(y)
            val ix = fx.toInt()
            val iy = fy.toInt()
            val tx = (x - fx).let { it * it * (3 - 2 * it) }
            val ty = (y - fy).let { it * it * (3 - 2 * it) }
            val top = lattice(ix, iy) + (lattice(ix + 1, iy) - lattice(ix, iy)) * tx
            val bottom = lattice(ix, iy + 1) + (lattice(ix + 1, iy + 1) - lattice(ix, iy + 1)) * tx
            return top + (bottom - top) * ty
        }
    }
}

/** Draws a whole scene in the app itself. */
class SceneAnimation(scene: Scene, private val boxLight: BoxLight? = null, private val cases: CaseLights = CaseLights()) {
    private val digits = Painter(scene.digits)
    private val boxes = Painter(boxLight?.takeIf { !it.followScene }?.let { Layer(colors = it.colors) } ?: scene.boxes)

    init {
        // Not the very first instant of the effect, and not the same one for every scene.
        val start = 20f + (scene.id.hashCode() and 63)
        digits.advance(start)
        boxes.advance(start)
    }

    fun advance(seconds: Float) {
        digits.advance(seconds)
        boxes.advance(seconds)
        sinceDrawn += seconds
    }

    private var sinceDrawn = 0f
    private val light = FloatArray(Geometry.BOXES * 3)
    private val still = TurningDigits()

    fun draw(minuteOfDay: Int, out: Look) {
        still.show(Geometry.figuresOf(minuteOfDay), "none", 0)
        draw(still, out)
    }

    fun draw(turning: TurningDigits, out: Look) {
        for (led in 0 until Geometry.DIGIT_LEDS) {
            val light = turning.light(led)
            if (light.amount <= 0 && light.spark <= 0) {
                out.setDigit(led, 0f, 0f, 0f)
                continue
            }
            val digit = Geometry.digitOf(led / Geometry.LEDS_PER_SEGMENT)
            val c = digits.at(Geometry.ledX[led], Geometry.ledY[led], digit, Geometry.DIGITS, led)
            fun glowing(channel: Int) = Painter.srgb(c[channel] * light.amount * (1 - light.spark) + SPARK[channel] * light.spark)
            out.setDigit(led, glowing(0), glowing(1), glowing(2))
        }
        for (box in 0 until Geometry.BOXES) {
            val x = box % Geometry.COLUMNS + .5f
            val y = box / Geometry.COLUMNS + .5f
            boxes.at(x, y, box, Geometry.BOXES, Geometry.DIGIT_LEDS + box).copyInto(light, box * 3)
        }
        boxLight?.let { cases.light(it, sinceDrawn, light) }
        sinceDrawn = 0f
        for (box in 0 until Geometry.BOXES) {
            out.setBox(box, Painter.srgb(light[box * 3]), Painter.srgb(light[box * 3 + 1]), Painter.srgb(light[box * 3 + 2]))
        }
        out.digitLevel = .8f
        out.boxLevel = .8f
    }

    companion object {
        /** The colour of what glitters during a transition, in linear light. */
        val SPARK = floatArrayOf(1f, .86f, .66f)
    }
}

/** The scenes of the clock, for the demo mode and until it has sent its own list. Same values as Scene.cpp. */
object BuiltInScenes {
    private fun layer(effect: String, speed: Int, vararg colors: Int, angle: Int = 0) =
        Layer(effect, colors.map { Rgb(it) }, speed, angle)

    val all = listOf(
        Scene("classic", "Classique", layer("paint", 50, 0xf1704f, 0x65cafa), layer("paint", 50, 0x00c2e4)),
        Scene("sunset", "Coucher de soleil", layer("gradient", 30, 0x9a3fd0, 0xf0457a, 0xff7a3d, 0xffc15e, angle = 80),
            layer("gradient", 30, 0x6a2fb0, 0xd83a78, 0xff7a3d, angle = 80)),
        Scene("ocean", "Océan", layer("waves", 45, 0x1c5fd6, 0x1e9be8, 0x2fdccb, 0xb8f5ea),
            layer("waves", 35, 0x0b3fa8, 0x1273c4, 0x1cb8b0)),
        Scene("aurora", "Aurore", layer("aurora", 45, 0x2ff0a5, 0x35d6ee, 0x8f6bff, 0xf070d0),
            layer("aurora", 40, 0x14a878, 0x2a7fd0, 0x6a45d8)),
        Scene("embers", "Braises", layer("embers", 50, 0xff2a0a, 0xff5f1a, 0xffb040),
            layer("embers", 45, 0x8a1202, 0xf03a0c, 0xff8a2c)),
        Scene("forest", "Forêt", layer("waves", 25, 0x2f9a4a, 0x74cc48, 0xd4ea70),
            layer("waves", 20, 0x176a38, 0x2f9560, 0xc8b858)),
        Scene("christmas", "Noël", layer("twinkle", 50, 0xf02a35, 0x25b858, 0xffe3a3),
            layer("twinkle", 50, 0x1c9a48, 0xe02530, 0xffdf9a)),
        Scene("candle", "Bougie", layer("candle", 50, 0xff8a2a, 0xffc873), layer("candle", 50, 0xe06a18, 0xffa648)),
    )
}

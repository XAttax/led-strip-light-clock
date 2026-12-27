package io.github.xattax.ledclock.model

import kotlin.math.abs
import kotlin.math.exp
import kotlin.math.floor
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt

/**
 * What the display cases do on their own: the code of the firmware (CaseEffects.cpp), for the previews and the demo
 * mode. CaseEffectsTest checks that both agree.
 */
object CaseEffects {
    const val STEADY = "steady"
    const val RAINBOW = "rainbow"

    /** The names of the protocol. */
    val all = listOf(STEADY, "candle", "water", "storm", RAINBOW)

    /** For a case that was off: it needs a light before it can have a life. */
    fun typicalColor(effect: String) = when (effect) {
        "candle" -> Rgb(0xff8a2a)
        "water" -> Rgb(0x1290e0)
        "storm" -> Rgb(0x3c62ff)
        else -> Rgb(0xffe4c3)
    }

    /** `color`: linear light, 3 values from `start`, replaced by what the case shows at this instant. */
    fun apply(effect: String, color: FloatArray, start: Int, cell: Int, ms: Long) {
        if (color[start] + color[start + 1] + color[start + 2] <= 0) return
        when (effect) {
            "candle" -> candle(color, start, cell, ms)
            "water" -> water(color, start, cell, ms)
            "storm" -> storm(color, start, cell, ms)
            RAINBOW -> rainbow(color, start, cell, ms)
        }
    }

    private fun candle(color: FloatArray, start: Int, cell: Int, ms: Long) {
        val breath = Painter.noise(pace(ms, 380), cell * 7.3f + 3)
        val flicker = Painter.noise(pace(ms, 90), cell * 5.1f + 50)
        val draught = smooth(.62f, .85f, Painter.noise(pace(ms, 1300), cell * 3.7f + 120))
        val flame = .35f + .65f * smooth(.2f, .75f, breath * .5f + flicker * .5f)
        val light = flame * (1 - .6f * draught * (1 - flicker))
        color[start] *= light
        color[start + 1] *= (.7f + .3f * light) * light
        color[start + 2] *= (.4f + .6f * light) * light
    }

    private fun water(color: FloatArray, start: Int, cell: Int, ms: Long) {
        val x = (cell % Geometry.COLUMNS).toFloat()
        val y = (cell / Geometry.COLUMNS).toFloat()
        val a = Painter.noise(pace(ms, 640) + x * .7f, y * .8f + 10)
        val b = Painter.noise(pace(ms, 910) - x * .9f + 60, y * .7f + 30)
        val line = smooth(.5f, .98f, 1 - abs(a - b) * 1.6f)
        blend(color, start, .22f + .78f * line, .8f, 1f, 1f, .4f * line * line * line)
    }

    private fun storm(color: FloatArray, start: Int, cell: Int, ms: Long) {
        val cloud = .08f + .14f * Painter.noise(pace(ms, 1100) + cell % Geometry.COLUMNS * .5f, 80f)
        val strike = (ms / STRIKE_MS and 255).toInt()
        var flash = 0f
        if (Painter.lattice(strike, 17) > .2f) {
            val since = ms % STRIKE_MS - 3000 * Painter.lattice(strike, 18)
            val again = 130 + 120 * Painter.lattice(strike, 19)
            fun burst(at: Float, power: Float) {
                if (since >= at) flash = max(flash, power * exp((at - since) / 110))
            }
            burst(0f, .7f)
            burst(again, 1f)
            if (Painter.lattice(strike, 20) > .5f) burst(again + 330, .6f)
            flash *= .5f + .5f * Painter.lattice(strike, 30 + cell)
        }
        blend(color, start, cloud, .8f, .9f, 1f, flash)
    }

    private fun rainbow(color: FloatArray, start: Int, cell: Int, ms: Long) {
        val turn = 1 + ms % ROUND_MS / ROUND_MS.toFloat() - cell % Geometry.COLUMNS * .08f - cell / Geometry.COLUMNS * .04f
        val hue = (turn - floor(turn)) * 6
        for ((i, shift) in SHIFTS.withIndex()) {
            val distance = abs((hue + shift) % 6 - 3)
            color[start + i] = Painter.linear((255 * (distance - 1).coerceIn(0f, 1f)).roundToInt())
        }
    }

    /** The color times `light`, then some of (r, g, b) over it. */
    private fun blend(color: FloatArray, start: Int, light: Float, r: Float, g: Float, b: Float, amount: Float) {
        color[start] = color[start] * light * (1 - amount) + r * amount
        color[start + 1] = color[start + 1] * light * (1 - amount) + g * amount
        color[start + 2] = color[start + 2] * light * (1 - amount) + b * amount
    }

    /** Museum: the only case in full light, among the ones that are not off. -1: there is nothing to choose from. */
    fun spotlit(on: List<Int>, eachMs: Long, ms: Long): Int {
        if (on.isEmpty()) return -1
        val stride = listOf(5, 3, 2).firstOrNull { it < on.size && coprime(it, on.size) } ?: 1
        return on[(ms / eachMs * stride % on.size).toInt()]
    }

    private fun coprime(prime: Int, n: Int) = n % prime != 0

    /** What the other ones keep of their light. */
    const val IN_THE_SHADE = .06f

    const val WAVE_MS = 5000L

    /** On the hour. `hold`: how much the wave decides of the light. `crest`: how much of its own colour it adds. */
    class Wave(val hold: Float, val light: Float, val crest: Float)

    fun wave(cell: Int, ms: Long): Wave {
        val from = -2f
        val to = Geometry.COLUMNS + 2f
        val x = cell % Geometry.COLUMNS + .5f + cell / Geometry.COLUMNS * .4f
        val back = ms > WAVE_MS / 2
        val way = ((if (back) ms - WAVE_MS / 2 else ms) / 2200f).coerceIn(0f, 1f)
        val top = if (back) to + (from - to) * way else from + (to - from) * way
        val crest = exp(-(x - top) * (x - top) * .9f)
        val hold = if (back) 1 - smooth(0f, 1.6f, x - top) else smooth(0f, 350f, ms.toFloat())
        return Wave(hold, max(IN_THE_SHADE, crest), crest * .5f)
    }

    private const val STRIKE_MS = 4600L
    private const val ROUND_MS = 24_000L
    private val SHIFTS = floatArrayOf(0f, 4f, 2f)

    private fun pace(ms: Long, step: Long) = ms % (step * 256) / step.toFloat()

    private fun smooth(from: Float, to: Float, v: Float): Float {
        val t = ((v - from) / (to - from)).coerceIn(0f, 1f)
        return t * t * (3 - 2 * t)
    }
}

/** The light of the 14 cases over time, like Renderer::lightCases. */
class CaseLights(private var ms: Long = 20_000) {
    private val spot = FloatArray(Geometry.BOXES) { 1f }
    private var waveAt: Long? = null
    private var last: BoxLight? = null
    private var editedAt = Long.MIN_VALUE / 2

    fun startWave() {
        waveAt = ms
    }

    /** `colors`: linear light, 3 values per case, replaced by what the clock shows. */
    fun light(settings: BoxLight, seconds: Float, colors: FloatArray) {
        ms += (seconds * 1000).toLong()
        val on = (0 until Geometry.BOXES).filter { colors[it * 3] + colors[it * 3 + 1] + colors[it * 3 + 2] > 0 }
        val before = last
        if (before != null && before.copy(spotlight = null, wave = null) != settings.copy(spotlight = null, wave = null)) editedAt = ms
        last = settings
        val edited = ms - editedAt < 5000  // the museum waits, for all of them to be seen
        val each = if (edited) 0 else settings.spotlight ?: 0
        val spotlit = if (each > 0) CaseEffects.spotlit(on, each * 1000L, ms) else -1
        val waved = waveAt?.let { ms - it }?.takeIf { it < CaseEffects.WAVE_MS }
        for (cell in 0 until Geometry.BOXES) {
            if (!settings.followScene) CaseEffects.apply(settings.effectOf(cell), colors, cell * 3, cell, ms)
            val step = seconds / if (edited) .35f else .9f
            spot[cell] = if (spotlit < 0 || spotlit == cell) min(1f, spot[cell] + step) else max(0f, spot[cell] - step)
            val eased = spot[cell] * spot[cell] * (3 - 2 * spot[cell])
            var light = CaseEffects.IN_THE_SHADE + (1 - CaseEffects.IN_THE_SHADE) * eased
            var crest = 0f
            if (waved != null) {
                val wave = CaseEffects.wave(cell, waved)
                light += (wave.light - light) * wave.hold
                crest = wave.crest
            }
            for (c in 0..2) colors[cell * 3 + c] = colors[cell * 3 + c] * light * (1 - crest) + SceneAnimation.SPARK[c] * crest
        }
    }
}

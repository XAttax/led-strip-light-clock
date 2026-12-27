package io.github.xattax.ledclock.model

import kotlin.math.abs
import kotlin.math.max
import kotlin.math.min

/**
 * How a digit turns into the next one: the animations of the firmware (Transitions.cpp), for their previews and the
 * demo mode. TransitionsTest checks that both agree.
 */
object Transitions {
    /** The names of the protocol. */
    val all = listOf("fade", "wipe", "morph", "roll", "comet", "sparkle", "neon", "surprise", "none")

    /** Those that a clock older than version 2.2 knows. */
    val old = listOf("fade", "wipe", "none")

    /** Those that "surprise" picks from. */
    val surprises = all - setOf("fade", "surprise", "none")

    private const val LEDS = 7 * Geometry.LEDS_PER_SEGMENT

    fun durationMs(transition: String) = when (transition) {
        "none" -> 0
        "fade" -> 700
        "comet" -> 1400
        "sparkle" -> 1300
        "neon" -> 1200
        else -> 900
    }

    /** An LED of a digit: how much of the colour of the scene it shows, and how white it glows on top of that. */
    class Light {
        var amount = 0f
        var spark = 0f

        internal fun set(amount: Float, spark: Float = 0f): Light {
            this.amount = amount
            this.spark = spark
            return this
        }
    }

    /** `led`: 0 to 62 along the strip. `t`: from 0, exactly the old shape, to 1, exactly the new one. */
    fun light(transition: String, before: Int, after: Int, led: Int, t: Float, seed: Int, out: Light): Light {
        val segment = led / Geometry.LEDS_PER_SEGMENT
        val was = has(before, segment)
        val lit = has(after, segment)
        if (before == after || t >= 1) return out.set(unit(lit))
        if (t <= 0) return out.set(unit(was))
        return when (transition) {
            "fade" -> out.set(if (lit == was) unit(lit) else if (lit) ease(t) else 1 - ease(t))
            "wipe" -> {
                val passed = ease((t * 1.4f - Geometry.ledY[led] / Geometry.ROWS) / .4f)
                out.set(if (lit == was) unit(lit) else if (lit) passed else 1 - passed)
            }
            "morph" -> out.set(morph(before, after, segment, (led % Geometry.LEDS_PER_SEGMENT + .5f) / Geometry.LEDS_PER_SEGMENT, t))
            "roll" -> {
                val y = Geometry.ledY[led] + ease(t) * PITCH
                out.set(max(passing(before, segment, y), passing(after, segment, y - PITCH)))
            }
            "comet" -> {
                val gap = t * (1 + TAIL + .01f) - (led + .5f) / LEDS
                if (gap < 0) return out.set(unit(was))
                val glow = (1 - gap / TAIL).coerceIn(0f, 1f)
                out.set(max(unit(lit), glow * glow), .75f * glow * glow * glow * glow)
            }
            "sparkle" -> {
                val u = (t - Painter.lattice(led, seed) * (1 - FLASH)) / FLASH
                if (u <= 0) return out.set(unit(was))
                if (u >= 1 || !(was || lit)) return out.set(unit(lit))
                val flash = (1 - u) * (1 - u)
                if (was && lit) out.set(1f, .6f * flash) else out.set(if (lit) 1f else 1 - u, .9f * flash)
            }
            "neon" -> {
                if (was == lit) return out.set(unit(lit))
                if (!lit) return out.set((1 - t * 8).coerceIn(0f, 1f))
                val u = (t - .3f * Painter.lattice(segment, seed)) / .65f
                if (u <= 0) return out.set(0f)
                if (u >= 1) return out.set(1f)
                val caught = Painter.lattice(segment * 31 + (u * 9).toInt(), seed + 77) < .25f + .75f * u
                out.set(if (caught) .55f + .45f * u else .07f)
            }
            else -> out.set(unit(lit))
        }
    }

    private const val PITCH = 2.5f
    private const val TAIL = .22f
    private const val FLASH = .3f

    private fun unit(on: Boolean) = if (on) 1f else 0f
    private fun has(shape: Int, segment: Int) = shape shr segment and 1 == 1
    private fun ease(v: Float) = v.coerceIn(0f, 1f).let { it * it * (3 - 2 * it) }

    // Corners of a digit: 0 1 at the top, 2 3 in the middle, 4 5 at the bottom. Segments along the strip.
    private val from = intArrayOf(3, 1, 0, 2, 3, 5, 4)
    private val to = intArrayOf(1, 0, 2, 3, 5, 4, 2)

    private fun reaches(shape: Int, corner: Int) = (0..6).any { has(shape, it) && (from[it] == corner || to[it] == corner) }

    private fun morph(before: Int, after: Int, segment: Int, along: Float, t: Float): Float {
        val arriving = has(after, segment)
        if (arriving == has(before, segment)) return unit(arriving)
        val others = if (arriving) before else after
        val start = reaches(others, from[segment])
        val end = reaches(others, to[segment])
        val distance = when {
            start && end -> 2 * min(along, 1 - along)
            start -> along
            end -> 1 - along
            else -> 2 * abs(along - .5f)
        }
        val reach = if (arriving) ease(t) else 1 - ease(t)
        return ((reach * 1.25f - distance) / .25f).coerceIn(0f, 1f)
    }

    private fun passing(shape: Int, segment: Int, y: Float): Float {
        fun bar(s: Int, at: Float) = if (has(shape, s)) (1 - abs(y - at) / .3f).coerceIn(0f, 1f) else 0f
        if (segment == 1 || segment == 3 || segment == 5) return maxOf(bar(1, 0f), bar(3, 1f), bar(5, 2f))
        fun edge(inside: Float) = (inside * 10 + .5f).coerceIn(0f, 1f)
        val right = segment == 0 || segment == 4
        val upper = if (has(shape, if (right) 0 else 2)) edge(y) * edge(1 - y) else 0f
        val lower = if (has(shape, if (right) 4 else 6)) edge(y - 1) * edge(2 - y) else 0f
        return min(1f, upper + lower)
    }
}

/** The four digits of a clock drawn by the phone, that turn when what they show changes. */
class TurningDigits {
    private var figures: IntArray? = null
    private val before = IntArray(Geometry.DIGITS)
    private val after = IntArray(Geometry.DIGITS)
    private val changedAt = LongArray(Geometry.DIGITS)
    private var chosen = ""
    private var playing = "none"
    private var duration = 0f
    private var seed = 0
    private var ms = 0L
    private val light = Transitions.Light()

    /** `figures`: from left to right, -1 for none. `quick`: they change every second. */
    fun show(figures: IntArray, transition: String, ms: Long, quick: Boolean = false) {
        this.ms = ms
        val replay = chosen.isNotEmpty() && chosen != transition  // like the clock, shows what has just been chosen
        chosen = transition
        val previous = this.figures
        if (figures.contentEquals(previous) && !replay) return
        seed = (ms * 7919 and 255).toInt()
        playing = when {
            previous == null -> "none"
            transition == "surprise" -> if (quick) "roll" else (Transitions.surprises - playing).random()
            transition == "neon" && quick -> "fade"
            else -> transition
        }
        duration = Transitions.durationMs(playing) * if (quick) .45f else 1f
        var rank = 0
        for (digit in Geometry.DIGITS - 1 downTo 0) {
            val figure = figures[digit]
            val last = previous?.get(digit) ?: -1
            if (figure == last && !(replay && figure >= 0)) continue
            before[digit] = Geometry.shapeOf(if (figure == last) (figure + 9) % 10 else last)
            after[digit] = Geometry.shapeOf(figure)
            changedAt[digit] = ms + 70L * rank++
        }
        this.figures = figures
    }

    fun light(led: Int): Transitions.Light {
        val segment = led / Geometry.LEDS_PER_SEGMENT
        val digit = Geometry.digitOf(segment)
        val t = if (duration == 0f) 1f else (ms - changedAt[digit]) / duration
        val along = led % (7 * Geometry.LEDS_PER_SEGMENT)
        return Transitions.light(playing, before[digit], after[digit], along, t, seed + segment / 7 * 13, light)
    }
}

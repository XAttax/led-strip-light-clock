package io.github.xattax.ledclock.model

import kotlin.math.abs
import kotlin.math.exp

/** One image of the clock: sRGB colours from 0 to 1, and brightness as the eye sees it. */
class Look {
    val digits = FloatArray(Geometry.DIGIT_LEDS * 3)
    val boxes = FloatArray(Geometry.BOXES * 3)
    var digitLevel = 0f
    var boxLevel = 0f

    /** The LED that is alone during the calibration, or -1. */
    var soloLed = -1

    fun setDigit(led: Int, r: Float, g: Float, b: Float) = set(digits, led, r, g, b)
    fun setBox(box: Int, r: Float, g: Float, b: Float) = set(boxes, box, r, g, b)

    private fun set(array: FloatArray, index: Int, r: Float, g: Float, b: Float) {
        array[index * 3] = r
        array[index * 3 + 1] = g
        array[index * 3 + 2] = b
    }

    fun copyFrom(other: Look) {
        other.digits.copyInto(digits)
        other.boxes.copyInto(boxes)
        digitLevel = other.digitLevel
        boxLevel = other.boxLevel
        soloLed = other.soloLed
    }

    /** Moves towards `target`: images come 15 times per second, the screen shows 120. Returns false once there. */
    fun glide(target: Look, seconds: Float): Boolean {
        val pull = 1 - exp(-seconds / 0.05f)
        var gap = 0f
        fun move(from: Float, to: Float): Float {
            gap = maxOf(gap, abs(to - from))
            return from + (to - from) * pull
        }
        for (i in digits.indices) digits[i] = move(digits[i], target.digits[i])
        for (i in boxes.indices) boxes[i] = move(boxes[i], target.boxes[i])
        digitLevel = move(digitLevel, target.digitLevel)
        boxLevel = move(boxLevel, target.boxLevel)
        soloLed = target.soloLed
        if (gap > 0.004f) return true
        copyFrom(target)
        return false
    }

    /** The average colour of a digit (0 is the leftmost), over what is lit. */
    fun digitColor(digit: Int): Rgb {
        val sum = FloatArray(3)
        var count = 0
        for (led in 0 until Geometry.DIGIT_LEDS) {
            if (Geometry.digitOf(led / Geometry.LEDS_PER_SEGMENT) != digit) continue
            if (digits[led * 3] + digits[led * 3 + 1] + digits[led * 3 + 2] < 0.05f) continue
            for (c in 0..2) sum[c] += digits[led * 3 + c]
            count++
        }
        if (count == 0) return Rgb(0xffffff)
        return Rgb((sum[0] / count * 255).toInt(), (sum[1] / count * 255).toInt(), (sum[2] / count * 255).toInt())
    }

    companion object {
        const val WIRE_SIZE = 4 + (Geometry.DIGIT_LEDS + Geometry.BOXES) * 3

        /** The binary messages of the live view. Returns null for a format that this app does not know. */
        fun fromWire(bytes: ByteArray): Look? {
            if (bytes.size != WIRE_SIZE || bytes[0].toInt() != 1) return null
            fun unit(i: Int) = (bytes[i].toInt() and 255) / 255f
            return Look().apply {
                soloLed = (bytes[1].toInt() and 255) - 1
                digitLevel = unit(2)
                boxLevel = unit(3)
                for (i in digits.indices) digits[i] = unit(4 + i)
                for (i in boxes.indices) boxes[i] = unit(4 + digits.size + i)
            }
        }
    }
}

package io.github.xattax.ledclock.model

/**
 * Where every light is: the same grid of 7 x 2 square boxes as `Geometry.h` in the firmware.
 * x runs from 0 (left) to 7 (right), y from 0 (top) to 2 (bottom).
 */
object Geometry {
    const val COLUMNS = 7
    const val ROWS = 2
    const val BOXES = COLUMNS * ROWS
    const val DIGITS = 4
    const val SEGMENTS = DIGITS * 7
    const val LEDS_PER_SEGMENT = 9
    const val DIGIT_LEDS = SEGMENTS * LEDS_PER_SEGMENT

    /** One end of a segment and the other, in the order of its LEDs. */
    class Segment(val fromX: Float, val fromY: Float, val toX: Float, val toY: Float) {
        val horizontal get() = fromY == toY
    }

    /** Along the strip: rightmost digit first, and in each one b a f g c d e. */
    val segments: List<Segment> = List(SEGMENTS) { index ->
        val left = 2f * (DIGITS - 1 - index / 7)
        val right = left + 1
        when (index % 7) {
            0 -> Segment(right, 1f, right, 0f)
            1 -> Segment(right, 0f, left, 0f)
            2 -> Segment(left, 0f, left, 1f)
            3 -> Segment(left, 1f, right, 1f)
            4 -> Segment(right, 1f, right, 2f)
            5 -> Segment(right, 2f, left, 2f)
            else -> Segment(left, 2f, left, 1f)
        }
    }

    val ledX = FloatArray(DIGIT_LEDS) { i -> segments[i / LEDS_PER_SEGMENT].run { fromX + (toX - fromX) * along(i) } }
    val ledY = FloatArray(DIGIT_LEDS) { i -> segments[i / LEDS_PER_SEGMENT].run { fromY + (toY - fromY) * along(i) } }

    private fun along(led: Int) = (led % LEDS_PER_SEGMENT + 0.5f) / LEDS_PER_SEGMENT

    /** 0 is the leftmost digit. */
    fun digitOf(segment: Int) = DIGITS - 1 - segment / 7

    /** Which segments, in strip order, draw each figure. */
    private val figures = intArrayOf(0x77, 0x11, 0x6b, 0x3b, 0x1d, 0x3e, 0x7e, 0x13, 0x7f, 0x3f)

    /** `figures`: the 4 digits from left to right, -1 for none. */
    fun isLit(segment: Int, figures4: IntArray): Boolean {
        val figure = figures4[digitOf(segment)]
        return figure in 0..9 && this.figures[figure] shr (segment % 7) and 1 == 1
    }

    /** The segments of a figure, one bit each. Nothing for -1. */
    fun shapeOf(figure: Int) = figures.getOrElse(figure) { 0 }

    fun figuresOf(minuteOfDay: Int) =
        intArrayOf(minuteOfDay / 600, minuteOfDay / 60 % 10, minuteOfDay % 60 / 10, minuteOfDay % 10)
}

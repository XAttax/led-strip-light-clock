package io.github.xattax.ledclock.model

import kotlin.math.abs
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class TransitionsTest {
    /** The previews must not promise something else than what the wall will show. */
    @Test
    fun `transitions are the ones of the firmware`() {
        val lines = javaClass.getResource("/transitions.txt")!!.readText().trim().lines()
        val light = Transitions.Light()
        for (line in lines) {
            val (name, before, after, led, t) = line.split(' ')
            val (seed, amount, spark) = line.split(' ').drop(5)
            Transitions.light(name, before.toInt(), after.toInt(), led.toInt(), t.toFloat(), seed.toInt(), light)
            assertTrue("$line, here ${light.amount} ${light.spark}", abs(light.amount - amount.toFloat()) < .002f)
            assertTrue("$line, here ${light.amount} ${light.spark}", abs(light.spark - spark.toFloat()) < .002f)
        }
        assertEquals(Transitions.all.toSet() - "surprise", lines.map { it.substringBefore(' ') }.toSet())
    }

    @Test
    fun `digits turn when they change and then rest`() {
        val digits = TurningDigits()
        fun lit() = (0 until Geometry.DIGIT_LEDS).filter { digits.light(it).amount > .5f }.toSet()
        fun expected(figures: IntArray) = (0 until Geometry.DIGIT_LEDS).filter { Geometry.isLit(it / 9, figures) }.toSet()
        for ((before, after) in listOf(
            intArrayOf(0, 9, 5, 9) to intArrayOf(1, 0, 0, 0),
            intArrayOf(-1, 1, 0, 0) to intArrayOf(-1, -1, 5, 9),
        )) for (transition in Transitions.all) {
            digits.show(before, transition, 0)
            digits.show(before, transition, 5_000)
            assertEquals(expected(before), lit())
            digits.show(after, transition, 6_000)
            if (transition != "none") assertEquals(expected(before), lit())
            digits.show(after, transition, 8_000)
            assertEquals(expected(after), lit())
            digits.show(before, transition, 9_000, quick = true)
            digits.show(before, transition, 9_990, quick = true)  // before the next second
            assertEquals(expected(before), lit())
        }
    }

    @Test
    fun `countdowns read like on the wall`() {
        assertEquals(listOf(-1, 5, 0, 0), timerFigures(300).toList())
        assertEquals(listOf(1, 0, 0, 5), timerFigures(605).toList())
        assertEquals(listOf(-1, -1, 5, 9), timerFigures(59).toList())
        assertEquals(listOf(-1, -1, -1, 9), timerFigures(9).toList())
        assertEquals(listOf(0, 0, 0, 0), timerFigures(0).toList())
        assertEquals(listOf(9, 9, 5, 9), timerFigures(5_999).toList())
        assertEquals(listOf(-1, 1, 4, 0), timerFigures(6_000).toList())
        assertEquals(listOf(2, 3, 5, 9), timerFigures(23 * 3600 + 59 * 60).toList())
        assertEquals("5:00", timerText(300))
        assertEquals("1:02:05", timerText(3_725))
        assertEquals("45 s", timerText(45))
        assertEquals("45", timerNumber(45))
    }
}

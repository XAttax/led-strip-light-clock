package io.github.xattax.ledclock.model

import kotlin.math.abs
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class PainterTest {
    /** The thumbnails must not promise something else than what the clock will show. */
    @Test
    fun `effects are the ones of the firmware`() {
        val lines = javaClass.getResource("/painter.txt")!!.readText().trim().lines()
        for (line in lines) {
            val (id, seconds, layerName, index) = line.split(' ')
            val expected = line.split(' ').drop(4).map { it.toFloat() }
            val scene = BuiltInScenes.all.first { it.id == id }
            val i = index.toInt()
            val painter = Painter(if (layerName == "digits") scene.digits else scene.boxes)
            painter.advance(seconds.toFloat())
            val color = if (layerName == "digits") {
                val digit = Geometry.digitOf(i / Geometry.LEDS_PER_SEGMENT)
                painter.at(Geometry.ledX[i], Geometry.ledY[i], digit, Geometry.DIGITS, i)
            } else {
                painter.at(i % 7 + .5f, i / 7 + .5f, i, Geometry.BOXES, Geometry.DIGIT_LEDS + i)
            }
            for (c in 0..2) assertTrue("$line, here ${color.toList()}", abs(color[c] - expected[c]) < .004f)
        }
        assertEquals(8 * 3 * (15 + 5), lines.size)
    }

    @Test
    fun `figures light the right segments`() {
        val lit = (0 until Geometry.SEGMENTS).count { Geometry.isLit(it, Geometry.figuresOf(8 * 60 + 8)) }
        assertEquals(6 + 7 + 6 + 7, lit)
        val one = (0 until Geometry.SEGMENTS).filter { Geometry.isLit(it, intArrayOf(1, -1, -1, -1)) }.map { Geometry.segments[it] }
        assertTrue(one.size == 2 && one.all { it.fromX == 1f && it.toX == 1f })
    }
}

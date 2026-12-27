package io.github.xattax.ledclock.model

import kotlin.math.abs
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class CaseEffectsTest {
    private val lines = javaClass.getResource("/cases.txt")!!.readText().trim().lines().map { it.split(' ') }

    @Test
    fun `effects, museum and wave are the ones of the firmware`() {
        for (line in lines) {
            when (line[0]) {
                "effect" -> {
                    val color = FloatArray(3) { Painter.linear(listOf(0xff, 0x9a, 0x3c)[it]) }
                    CaseEffects.apply(line[1], color, 0, line[2].toInt(), line[3].toLong())
                    check(line, color.toList())
                }
                "wave" -> CaseEffects.wave(line[1].toInt(), line[2].toLong()).run { check(line, listOf(hold, light, crest)) }
                "spotlit" -> {
                    val on = List(line[1].toInt()) { it }
                    assertEquals(line.drop(2).map { it.toInt() }, List(16) { CaseEffects.spotlit(on, 5000, it * 5000L + 123) })
                }
            }
        }
        assertEquals(CaseEffects.all, lines.filter { it[0] == "effect" }.map { it[1] }.distinct())
    }

    private fun check(line: List<String>, found: List<Float>) {
        val expected = line.takeLast(3).map { it.toFloat() }
        assertTrue("$line, here $found", expected.zip(found).all { (a, b) -> abs(a - b) < .004f })
    }

    @Test
    fun `an effect keeps the colours`() {
        val red = Rgb(0xff0000)
        val off = Rgb(0)
        val light = BoxLight(colors = listOf(red), effects = listOf("steady")).paint(setOf(3), off)
        val animated = light.animate(setOf(2, 3), "candle")
        assertEquals(listOf("steady", "steady", "candle", "candle", "steady"), animated.effects!!.take(5))
        assertEquals(red, animated.all[2])
        assertEquals(CaseEffects.typicalColor("candle"), animated.all[3])  // it was off: nobody would see the flame
        assertEquals(listOf("candle"), animated.animate(emptySet(), "candle").effects)
        assertEquals("candle", animated.paint(setOf(2), Rgb(0x00ff00)).effectOf(2))
    }

    @Test
    fun `a colour takes the place of a rainbow`() {
        val light = BoxLight(effects = listOf("rainbow"), spotlight = 10, wave = false).paint(setOf(1), Rgb(0xff0000))
        assertEquals(listOf("rainbow", "steady", "rainbow"), light.effects!!.take(3))
        assertEquals(10, light.spotlight)
        assertEquals(false, light.wave)
    }

    @Test
    fun `an older clock is not told about what it does not know`() {
        val old = ProtocolJson.decodeFromString<Settings>("""{"boxLight": {"followScene": false, "colors": ["#ff0000"]}}""")
        assertNull(old.boxLight.effects)
        val changed = old.copy(boxLight = old.boxLight.paint(setOf(1), Rgb(0x00ff00)))
        assertEquals(setOf("followScene", "colors"), changed.changesSince(old)["boxLight"]!!.let { it as kotlinx.serialization.json.JsonObject }.keys)
    }
}

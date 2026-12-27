package io.github.xattax.ledclock.model

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class SettingsTest {
    private val red = Rgb(0xff0000)
    private val blue = Rgb(0x0000ff)

    @Test
    fun `only what changed is sent`() {
        val old = Settings()
        assertEquals("{}", old.changesSince(old).toString())
        assertEquals("""{"brightness":70}""", old.copy(brightness = 70).changesSince(old).toString())
        val night = old.copy(night = old.night.copy(from = 1320)).changesSince(old)
        assertEquals("""{"night":{"enabled":true,"from":1320,"to":480,"warm":true}}""", night.toString())
    }

    @Test
    fun `messages of a newer clock are understood`() {
        val message = ProtocolJson.decodeFromString<LiveMessage>(
            """{"settings":{"on":false,"brightness":12,"timer":{"left":3},"scene":{"id":"x","digits":{"effect":"new","colors":["#0a0b0c"]}}},"boxesMapped":true}""",
        )
        assertEquals(false, message.settings!!.on)
        assertEquals(Rgb(0x0a0b0c), message.settings.scene.digits.colors.single())
        assertEquals("#0a0b0c", Rgb(0x0a0b0c).toString())
        assertNull(message.error)
    }

    @Test
    fun `digits are painted one by one`() {
        val classic = Settings(scene = BuiltInScenes.all.first())
        val (hours, minutes) = classic.scene.digits.colors
        assertEquals(listOf(hours, hours, minutes, minutes), classic.digitColors())
        val painted = classic.paintDigits(setOf(1, 3), red, shown = emptyList())
        assertEquals(listOf(hours, red, minutes, red), painted.scene.digits.colors)
        assertEquals("", painted.scene.id)

        // On an animated scene, the other digits keep the colour they had at that moment.
        val waves = Settings(scene = BuiltInScenes.all[2])
        assertNull(waves.digitColors())
        val frozen = waves.paintDigits(setOf(0), red, shown = List(4) { blue })
        assertEquals(Layer(Layer.PAINT, listOf(red, blue, blue, blue)), frozen.scene.digits)
    }

    @Test
    fun `boxes are painted one by one`() {
        val light = BoxLight(colors = listOf(blue)).paint(setOf(2), red)
        assertEquals(14, light.colors.size)
        assertEquals(listOf(blue, blue, red, blue), light.colors.take(4))
        assertEquals(BoxLight(colors = listOf(red)), light.paint(emptySet(), red))
        assertEquals(false, BoxLight(followScene = true).paint(setOf(1), red).followScene)
    }

    @Test
    fun `images are read, unknown formats are not`() {
        val bytes = ByteArray(Look.WIRE_SIZE)
        bytes[0] = 1
        bytes[1] = 4
        bytes[2] = 255.toByte()
        bytes[4 + 251 * 3] = 255.toByte()  // red of the last LED of the leftmost digit
        bytes[4 + 252 * 3 + 13 * 3 + 2] = 255.toByte()  // blue of the last box
        val look = Look.fromWire(bytes)!!
        assertEquals(3, look.soloLed)
        assertEquals(1f, look.digitLevel)
        assertEquals(red, look.digitColor(0))
        assertEquals(1f, look.boxes[13 * 3 + 2])
        assertNull(Look.fromWire(bytes.copyOf(801)))
        assertNull(Look.fromWire(bytes.also { it[0] = 2 }))
    }
}

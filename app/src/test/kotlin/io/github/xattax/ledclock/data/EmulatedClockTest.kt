package io.github.xattax.ledclock.data

import io.github.xattax.ledclock.model.BuiltInScenes
import io.github.xattax.ledclock.model.CaseEffects
import io.github.xattax.ledclock.model.Countdown
import io.github.xattax.ledclock.model.ProtocolJson
import io.github.xattax.ledclock.model.Rgb
import io.github.xattax.ledclock.model.Settings
import io.github.xattax.ledclock.model.Transitions
import io.github.xattax.ledclock.quick.QuickControl
import java.io.File
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.filterNotNull
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test

/** The app against the real firmware, in the emulator. Started by scripts/test_app.py, skipped otherwise. */
class EmulatedClockTest {
    private val address = System.getProperty("clock.address").orEmpty()
    private val codeFile = File(System.getProperty("clock.codeFile").orEmpty())

    @Test
    fun `from pairing to forgetting`() = runBlocking(Dispatchers.Default) {
        assumeTrue(address.isNotEmpty())
        val api = ClockApi(address)
        codeFile.delete()
        api.askCode()
        withTimeout(5_000) { while (!codeFile.exists()) delay(50) }
        val code = codeFile.readText().trim()
        val wrong = runCatching { api.confirmCode(if (code == "0000") "1111" else "0000", "Test") }.exceptionOrNull()
        assertEquals(403, (wrong as Refusal).status)
        val token = api.confirmCode(code, "Téléphone de test")

        val now = { System.nanoTime() / 1_000_000 }
        val clock = RemoteClock(address, token, now) { null }
        val running = launch { clock.run() }
        withTimeout(90_000) {
            clock.link.first { it == Link.Online }

            // Same scenes on both sides: the demo mode and the thumbnails tell the truth.
            assertEquals(BuiltInScenes.all, clock.scenes().builtIn)

            // A colour goes to the wall and comes back in the image. First, the digits of the code turn into the time.
            delay(1_500)
            val delays = (0 until 8).map { i ->
                val color = if (i % 2 == 0) Rgb(0xff0000) else Rgb(0x0000ff)
                val start = System.nanoTime()
                clock.edit { it.paintDigits(setOf(0, 1, 2, 3), color, emptyList()).copy(boxLight = it.boxLight.paint(setOf(4), color)) }
                clock.look.filterNotNull().first { look ->
                    look.digitColor(3) == color && look.boxes[4 * 3] == color.r / 255f && look.boxes[4 * 3 + 2] == color.b / 255f
                }
                ((System.nanoTime() - start) / 1_000_000).also { delay(300) }
            }
            println("touch to image: $delays ms")
            assertTrue("$delays", delays.sorted()[4] < 250)  // the emulator hiccups now and then

            // The slider says what the wall shows, whether the user or the room has the last word.
            suspend fun light(reading: Int, name: String): Int {
                api.request("PUT", "/emulated/sensor", buildJsonObject { put("reading", JsonPrimitive(reading)) })
                clock.room.first { it == name }
                delay(7_000)
                return clock.settings.value!!.brightness.also { assertEquals(it / 100f, clock.look.value!!.digitLevel, .015f) }
            }
            suspend fun drag(to: Int): Int {
                for (value in listOf(80, 5, to)) clock.edit { it.copy(brightness = value) }.also { delay(100) }
                delay(2_500)
                assertEquals(to / 100f, clock.look.value!!.digitLevel, .015f)
                return clock.settings.value!!.brightness
            }
            clock.edit { it.copy(night = it.night.copy(enabled = false)) }
            light(2600, "lit")
            assertEquals(50f, drag(50).toFloat(), 1f)
            assertTrue(light(4095, "dark") < 45)
            assertEquals(20f, drag(20).toFloat(), 1f)
            assertEquals(50f, light(2600, "lit").toFloat(), 1f)
            clock.edit { it.copy(autoBrightness = false) }
            assertEquals(50f, light(4095, "dark").toFloat(), 1f)

            // What the user drags survives, and everything is accepted by the clock.
            for (value in 0..100 step 4) {
                clock.edit { it.copy(brightness = value, night = it.night.copy(from = value * 10), transition = "wipe") }
                delay(16)
            }
            delay(1_500)
            assertEquals(clock.settings.value, clock.state().settings)
            assertEquals(100, clock.state().settings.brightness)

            for (scene in BuiltInScenes.all) {
                clock.edit { it.copy(scene = scene) }
                delay(200)
                assertEquals(scene, clock.state().settings.scene)
            }

            // Each box has its own life, and the image that comes back shows it.
            clock.edit { it.copy(boxLight = it.boxLight.paint(emptySet(), Rgb(0xff9a3c))) }
            for (effect in CaseEffects.all) {
                clock.edit { it.copy(boxLight = it.boxLight.animate(setOf(CaseEffects.all.indexOf(effect)), effect)) }
                delay(100)
            }
            clock.edit { it.copy(boxLight = it.boxLight.copy(spotlight = 10, wave = false)) }
            delay(800)
            assertEquals(CaseEffects.all, clock.state().settings.boxLight.effects!!.take(5))
            assertEquals(10, clock.state().settings.boxLight.spotlight)
            assertEquals(false, clock.state().settings.boxLight.wave)
            clock.edit { it.copy(boxLight = it.boxLight.copy(spotlight = 0)) }
            delay(1_500)
            val seen = List(20) { delay(100).let { clock.look.value!!.boxes[1 * 3] } }
            assertTrue("$seen", seen.max() - seen.min() > .1f)  // the candle
            assertEquals(1f, clock.look.value!!.boxes[0], .01f)    // the steady one

            // What the widget sends.
            for (patch in listOf(QuickControl.power(false), QuickControl.brightness(15), QuickControl.scene(BuiltInScenes.all[5]))) {
                val answer = ProtocolJson.decodeFromString<Settings>(ClockApi(address, token).request("PATCH", "/settings", patch))
                assertEquals(patch["on"] == JsonPrimitive(true), answer.on)
            }
            clock.settings.filterNotNull().first { it.on && it.scene == BuiltInScenes.all[5] }

            val mine = BuiltInScenes.all[3].copy(id = "a-test", name = "À moi")
            clock.save(mine)
            assertEquals(listOf(mine), clock.scenes().saved)
            clock.delete("a-test")
            assertTrue(clock.scenes().saved.isEmpty())

            clock.lightBox(3)
            clock.look.filterNotNull().first { it.soloLed == 3 }
            clock.saveBoxOrder((13 downTo 0).toList())
            clock.boxesMapped.first { it }

            for (transition in Transitions.all) {
                clock.edit { it.copy(transition = transition) }
                delay(100)
                assertEquals(transition, clock.state().settings.transition)
            }

            // The countdown: the phone and the clock agree, whoever speaks.
            assertEquals(Countdown.State.Idle, clock.timer.value!!.state)
            clock.startTimer(120)
            assertEquals(clock.state().timer!!.left, clock.timer.value!!.leftMs(now()) / 1000.0, .3)
            clock.pauseTimer(true)
            clock.extendTimer(60)
            assertEquals(180, clock.timer.value!!.leftSeconds(now()))
            clock.pauseTimer(false)
            clock.startTimer(2)
            val started = now()
            clock.timer.first { it!!.state == Countdown.State.Done }
            assertEquals(2_000.0, (now() - started).toDouble(), 400.0)
            clock.stopTimer()
            assertEquals(Countdown(), clock.timer.value)

            clock.unpair()
            delay(500)
            assertEquals(Link.Online, clock.link.value)  // leaving on purpose is not a problem to report
        }
        running.cancelAndJoin()

        val stranger = RemoteClock(address, token, now) { null }
        withTimeout(5_000) { stranger.run() }  // returns by itself: the clock does not know this phone any more
        assertEquals(Link.Unpaired, stranger.link.value)
    }
}

package io.github.xattax.ledclock.data

import io.github.xattax.ledclock.model.Countdown
import io.github.xattax.ledclock.model.ProtocolJson
import io.github.xattax.ledclock.model.Settings
import java.util.concurrent.CopyOnWriteArrayList
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import mockwebserver3.Dispatcher
import mockwebserver3.MockResponse
import mockwebserver3.MockWebServer
import mockwebserver3.RecordedRequest
import okhttp3.Response
import okhttp3.WebSocket
import okhttp3.WebSocketListener
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

/** A fake clock that answers like the real one, and that can misbehave. */
private class FakeClock(var settings: Settings = Settings(), val port: Int = 0) {
    val received = CopyOnWriteArrayList<JsonObject>()
    var refuse: String? = null
    var accepts = true
    var connections = 0
    var now = 1_000_000L
    var timer: String? = null
    val timerRequests = CopyOnWriteArrayList<String>()
    @Volatile var socket: WebSocket? = null
    val server = MockWebServer()

    private val live = object : WebSocketListener() {
        override fun onOpen(webSocket: WebSocket, response: Response) {
            connections++
            if (!accepts) {
                webSocket.close(4401, "unpaired")
                return
            }
            socket = webSocket
            say(settings)
        }

        override fun onMessage(webSocket: WebSocket, text: String) {
            received += ProtocolJson.parseToJsonElement(text).jsonObject
            refuse?.let { webSocket.send("""{"error":"$it"}""") }
        }
    }

    init {
        server.dispatcher = object : Dispatcher() {
            override fun dispatch(request: RecordedRequest): MockResponse = when (request.url.encodedPath) {
                "/api/v1/live" -> MockResponse.Builder().webSocketUpgrade(live).build()
                "/api/v1/state" -> MockResponse(body = """{"settings":${ProtocolJson.encodeToString(settings)}}""")
                "/api/v1/timer" -> {
                    timerRequests += "${request.method} ${request.body?.utf8().orEmpty()}".trim()
                    MockResponse(body = timer!!)
                }
                else -> MockResponse(code = 404)
            }
        }
        server.start(port)
    }

    fun say(settings: Settings) {
        val countdown = timer?.let { ""","timer":$it""" }.orEmpty()
        socket!!.send("""{"settings":${ProtocolJson.encodeToString(settings)},"boxesMapped":true$countdown}""")
    }

    val address get() = "127.0.0.1:${server.port}"
}

class RemoteClockTest {
    private val fakes = mutableListOf<FakeClock>()

    private fun fake(settings: Settings = Settings()) = FakeClock(settings).also { fakes += it }

    @After
    fun stop() = fakes.forEach { it.server.close() }

    private fun using(fake: FakeClock, findAgain: suspend () -> String? = { null }, test: suspend (RemoteClock) -> Unit) =
        runBlocking(Dispatchers.Default) {
            val clock = RemoteClock(fake.address, "token", { fake.now }, findAgain)
            val running = launch { clock.run() }
            withTimeout(20_000) { test(clock) }
            running.cancelAndJoin()
        }

    private suspend fun until(what: String, condition: () -> Boolean) {
        repeat(200) {
            if (condition()) return
            delay(25)
        }
        throw AssertionError("never happened: $what")
    }

    @Test
    fun `a dragged slider is instant here, and sent at a reasonable pace`() {
        val fake = fake()
        using(fake) { clock ->
            clock.link.first { it == Link.Online }
            assertTrue(clock.boxesMapped.value)
            for (value in 1..100) {
                clock.edit { it.copy(brightness = value) }
                assertEquals(value, clock.settings.value!!.brightness)
                if (value % 10 == 0) fake.say(Settings(brightness = value - 9))  // late echoes must not pull the slider back
                delay(8)
            }
            until("the last value arrives") { fake.received.lastOrNull()?.get("brightness")?.jsonPrimitive?.int == 100 }
            assertTrue("${fake.received.size} messages", fake.received.size in 10..40)
            assertTrue(fake.received.all { it.keys == setOf("brightness") })
            assertEquals(100, clock.settings.value!!.brightness)
            fake.say(Settings(brightness = 100, transition = "comet"))
            until("the clock is listened to again") { clock.settings.value!!.transition == "comet" }
        }
    }

    @Test
    fun `two touches in a row both leave at once`() {
        val fake = fake()
        using(fake) { clock ->
            clock.link.first { it == Link.Online }
            for (value in listOf(10, 20, 30)) {
                clock.edit { it.copy(brightness = value) }
                delay(100)
                assertEquals(value, fake.received.last()["brightness"]!!.jsonPrimitive.int)
            }
        }
    }

    @Test
    fun `an edit that is refused does not stay on screen`() {
        val fake = fake()
        fake.refuse = "scene: no"
        using(fake) { clock ->
            clock.link.first { it == Link.Online }
            clock.edit { it.copy(brightness = 90) }
            until("the refused value goes away") { clock.settings.value!!.brightness == 50 }
        }
    }

    @Test
    fun `a cut is repaired without help`() {
        val fake = fake()
        using(fake) { clock ->
            clock.link.first { it == Link.Online }
            fake.socket!!.close(1001, "restarting")
            until("it connects again") { fake.connections == 2 && clock.link.value == Link.Online }
        }
    }

    @Test
    fun `a clock that moved is found again`() {
        val before = fake()
        val after = fake(Settings(brightness = 77))
        using(before, findAgain = { after.address }) { clock ->
            clock.link.first { it == Link.Online }
            before.server.close()
            until("it follows the clock") { clock.settings.value!!.brightness == 77 && clock.link.value == Link.Online }
        }
    }

    @Test
    fun `an unpaired phone says so and stops insisting`() {
        val fake = fake()
        fake.accepts = false
        using(fake) { clock ->
            clock.link.first { it == Link.Unpaired }
            delay(1500)
            assertEquals(1, fake.connections)
        }
    }

    @Test
    fun `a clock without a timer says nothing about it`() {
        val fake = fake()
        using(fake) { clock ->
            clock.link.first { it == Link.Online }
            assertEquals(null, clock.timer.value)
        }
    }

    @Test
    fun `the countdown goes on in the phone and does not jitter`() {
        val fake = fake()
        fake.timer = """{"state":"idle","duration":0,"left":0}"""
        using(fake) { clock ->
            clock.link.first { it == Link.Online }
            assertEquals(Countdown(), clock.timer.value)
            fake.timer = """{"state":"running","duration":300,"left":299.98}"""
            clock.startTimer(300)
            assertEquals(listOf("POST {\"seconds\":300}"), fake.timerRequests)
            val started = clock.timer.value!!
            assertEquals(1_299_980L, started.endsAt)
            assertEquals(300, started.leftSeconds(fake.now))
            assertEquals(240, started.leftSeconds(fake.now + 60_000))

            // Every change of the settings tells it again, a little late: the alarm of the phone must not move each time.
            fake.now += 10_120
            fake.timer = """{"state":"running","duration":300,"left":290.0}"""
            fake.say(Settings(brightness = 12))
            until("the settings arrive") { clock.settings.value!!.brightness == 12 }
            assertTrue(clock.timer.value === started)

            fake.timer = """{"state":"paused","duration":300,"left":200.5}"""
            clock.pauseTimer(true)
            assertEquals(201, clock.timer.value!!.leftSeconds(fake.now + 500_000))
            fake.timer = """{"state":"running","duration":360,"left":260.5}"""
            clock.extendTimer(60)
            fake.timer = """{"state":"idle","duration":0,"left":0}"""
            clock.stopTimer()
            assertEquals(Countdown(), clock.timer.value)
            assertEquals(listOf("PATCH {\"paused\":true}", "PATCH {\"add\":60}", "DELETE"), fake.timerRequests.drop(1))
        }
    }

    @Test
    fun `refusals carry the reason`() = runBlocking {
        val fake = fake()
        val refusal = runCatching { ClockApi(fake.address).request("GET", "/nothing") }.exceptionOrNull() as Refusal
        assertEquals(404, refusal.status)
    }
}

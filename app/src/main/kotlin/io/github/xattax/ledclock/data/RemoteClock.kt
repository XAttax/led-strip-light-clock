package io.github.xattax.ledclock.data

import android.os.SystemClock
import io.github.xattax.ledclock.model.Countdown
import io.github.xattax.ledclock.model.CountdownReport
import io.github.xattax.ledclock.model.LiveMessage
import io.github.xattax.ledclock.model.Look
import io.github.xattax.ledclock.model.ProtocolJson
import io.github.xattax.ledclock.model.Scene
import io.github.xattax.ledclock.model.Scenes
import io.github.xattax.ledclock.model.Settings
import java.io.IOException
import java.util.concurrent.TimeUnit
import kotlin.coroutines.resume
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.suspendCancellableCoroutine
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.encodeToJsonElement
import okhttp3.Request
import okhttp3.Response
import okhttp3.WebSocket
import okhttp3.WebSocketListener
import okio.ByteString

/**
 * The clock on the wall, through its live WebSocket.
 *
 * Edits show up at once here, and are sent at most 30 times per second. While the user is dragging
 * something, what the clock echoes is already late: it is only taken into account once they stop.
 */
class RemoteClock(
    address: String,
    private val token: String,
    /** Milliseconds that also count while the phone sleeps. */
    private val now: () -> Long = SystemClock::elapsedRealtime,
    /** Looks for the clock on the network when it does not answer: its address may have changed. */
    private val findAgain: suspend () -> String?,
) : Clock {
    @Volatile
    private var api = ClockApi(address, token)

    override val link = MutableStateFlow(Link.Connecting)
    override val settings = MutableStateFlow<Settings?>(null)
    override val look = MutableStateFlow<Look?>(null)
    override val boxesMapped = MutableStateFlow(false)
    override val room = MutableStateFlow<String?>(null)
    override val timer = MutableStateFlow<Countdown?>(null)

    private val lock = Any()
    private var socket: WebSocket? = null
    private var known: Settings? = null    // what the clock has, as far as we know
    private var echoed: Settings? = null   // what it said while the user was editing
    private var lastEdit = 0L
    @Volatile private var leaving = false
    private val edited = Channel<Unit>(Channel.CONFLATED)
    private val echoes = Channel<Unit>(Channel.CONFLATED)

    override suspend fun run() = coroutineScope {
        val sending = launch { sendEdits() }
        val listening = launch { adoptEchoes() }
        var failures = 0
        while (true) {
            val opened = connect(this)
            if (link.value == Link.Unpaired || leaving) break  // trying again would not help
            failures = if (opened) 1 else failures + 1
            // A short cut goes unnoticed: the twin just freezes for a second.
            link.value = if (failures < 2) Link.Connecting else Link.Offline
            if (failures >= 2) {
                val found = findAgain()
                if (found != null && found != api.address) {
                    api = ClockApi(found, token)
                    continue
                }
            }
            delay(500L shl failures.coerceAtMost(4))
        }
        sending.cancel()
        listening.cancel()
    }

    /** Returns once the connection is lost. True if it had worked. */
    private suspend fun connect(scope: CoroutineScope): Boolean = suspendCancellableCoroutine { continuation ->
        var opened = false
        fun ended() {
            synchronized(lock) { socket = null }
            if (continuation.isActive) continuation.resume(opened)
        }

        val request = Request.Builder()
            .url("http://${api.address}/api/v1/live")
            .header("Authorization", "Bearer $token")
            .build()
        val webSocket = ClockApi.http.newWebSocket(request, object : WebSocketListener() {
            override fun onMessage(webSocket: WebSocket, text: String) {
                val message = runCatching { ProtocolJson.decodeFromString<LiveMessage>(text) }.getOrNull() ?: return
                message.settings?.let { fresh ->
                    opened = true
                    synchronized(lock) { socket = webSocket }
                    boxesMapped.value = message.boxesMapped
                    room.value = message.room
                    receive(fresh)
                    timer.value = message.timer?.let(::known)
                    link.value = Link.Online
                }
                // A refused edit must not stay on screen as if it had worked.
                if (message.error != null) scope.launch { resync() }
            }

            override fun onMessage(webSocket: WebSocket, bytes: ByteString) {
                Look.fromWire(bytes.toByteArray())?.let { look.value = it }
            }

            override fun onClosing(webSocket: WebSocket, code: Int, reason: String) {
                if (code == UNPAIRED && !leaving) link.value = Link.Unpaired
                webSocket.close(1000, null)
                ended()
            }

            override fun onClosed(webSocket: WebSocket, code: Int, reason: String) = ended()
            override fun onFailure(webSocket: WebSocket, t: Throwable, response: Response?) = ended()
        })
        continuation.invokeOnCancellation {
            synchronized(lock) { socket = null }
            webSocket.close(1000, null)
            webSocket.cancel()
        }
    }

    /** Keeps the countdown that we have, rather than another one that only differs by the delay of the network. */
    private fun known(report: CountdownReport): Countdown {
        val fresh = report.at(now())
        return timer.value?.takeIf { it.sameAs(fresh) } ?: fresh
    }

    private fun receive(fresh: Settings) = synchronized(lock) {
        if (settings.value == null || quiet()) {
            adopt(fresh)
        } else {
            echoed = fresh
            echoes.trySend(Unit)
        }
    }

    private fun adopt(fresh: Settings) = synchronized(lock) {
        known = fresh
        echoed = null
        settings.value = fresh
    }

    private suspend fun resync() {
        try {
            adopt(api.state().settings)
        } catch (_: IOException) {
            // the connection is failing: the next one starts with fresh settings anyway
        }
    }

    private fun quiet() = System.nanoTime() - lastEdit > TimeUnit.MILLISECONDS.toNanos(QUIET_MS)

    override fun edit(change: (Settings) -> Settings) {
        synchronized(lock) {
            val before = settings.value
            if (before == null || socket == null) return
            settings.value = change(before)
            lastEdit = System.nanoTime()
        }
        edited.trySend(Unit)
    }

    private suspend fun sendEdits() {
        for (signal in edited) {
            synchronized(lock) {
                val now = settings.value
                val old = known
                if (now != null && old != null) {
                    val patch = now.changesSince(old)
                    if (patch.isNotEmpty() && socket?.send(patch.toString()) == true) known = now
                }
            }
            delay(33)
        }
    }

    /** Once the user has stopped, what the clock says is right again. */
    private suspend fun adoptEchoes() {
        for (signal in echoes) {
            while (!quiet()) delay(50)
            synchronized(lock) { if (quiet()) echoed?.let(::adopt) }
        }
    }

    override suspend fun state() = api.state()

    override suspend fun scenes() = ProtocolJson.decodeFromString<Scenes>(api.request("GET", "/scenes"))

    override suspend fun save(scene: Scene) {
        api.request("PUT", "/scenes/${scene.id}", ProtocolJson.encodeToJsonElement(scene))
    }

    override suspend fun delete(sceneId: String) {
        api.request("DELETE", "/scenes/$sceneId")
    }

    override suspend fun lightBox(led: Int) {
        api.request("POST", "/calibration/light", buildJsonObject { put("led", JsonPrimitive(led)) })
    }

    override suspend fun saveBoxOrder(order: List<Int>) {
        api.request("PUT", "/calibration", buildJsonObject { put("order", JsonArray(order.map(::JsonPrimitive))) })
    }

    override suspend fun unpair() {
        leaving = true  // the clock is going to close the connection
        try {
            api.request("DELETE", "/pair")
        } catch (e: IOException) {
            leaving = false
            throw e
        }
    }

    override suspend fun startTimer(seconds: Int) {
        timer.value = known(api.startTimer(seconds))
    }

    override suspend fun pauseTimer(paused: Boolean) {
        timer.value = known(api.pauseTimer(paused))
    }

    override suspend fun extendTimer(seconds: Int) {
        timer.value = known(api.extendTimer(seconds))
    }

    override suspend fun stopTimer() {
        timer.value = known(api.stopTimer())
    }

    private companion object {
        const val UNPAIRED = 4401
        const val QUIET_MS = 600L
    }
}

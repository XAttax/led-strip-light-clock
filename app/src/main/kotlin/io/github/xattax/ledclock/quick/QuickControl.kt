package io.github.xattax.ledclock.quick

import android.content.Context
import android.widget.Toast
import io.github.xattax.ledclock.data.ClockApi
import io.github.xattax.ledclock.data.Discovery
import io.github.xattax.ledclock.data.Known
import io.github.xattax.ledclock.data.Refusal
import io.github.xattax.ledclock.data.Store
import io.github.xattax.ledclock.model.ProtocolJson
import io.github.xattax.ledclock.model.Scene
import io.github.xattax.ledclock.model.Scenes
import io.github.xattax.ledclock.model.Settings
import java.io.IOException
import kotlinx.coroutines.TimeoutCancellationException
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withTimeout
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.encodeToJsonElement
import kotlinx.serialization.json.jsonObject

/** What can be done without opening the app, from the widget and the button of the quick settings. */
class QuickControl(context: Context) {
    private val context = context.applicationContext
    private val store = Store(this.context)

    /** Shows the change at once, then makes it. If the clock does not follow, says so and goes back. */
    suspend fun change(patch: JsonObject): Boolean {
        val before = store.known.first()
        remember { known -> known?.let { it.copy(settings = it.settings.with(patch)) } }
        val worked = lock.withLock {
            ask { api ->
                val settings = ProtocolJson.decodeFromString<Settings>(api.request("PATCH", "/settings", patch))
                remember { it?.copy(settings = settings) ?: Known(settings) }
            }
        }
        if (!worked) {
            Toast.makeText(context, "L'horloge ne répond pas", Toast.LENGTH_SHORT).show()
            remember { before }
        }
        return worked
    }

    /** Asks the clock how it is. When it is out of reach, what we knew stays. */
    suspend fun refresh() = ask { api ->
        val state = api.state()
        val scenes = ProtocolJson.decodeFromString<Scenes>(api.request("GET", "/scenes"))
        remember { Known(state.settings, scenes.saved + scenes.builtIn) }
    }

    /** The app is open, and knows better than anyone. */
    suspend fun learn(settings: Settings) = remember { it?.copy(settings = settings) ?: Known(settings) }
    suspend fun learn(scenes: Scenes) = remember { it?.copy(scenes = scenes.saved + scenes.builtIn) }

    suspend fun known(): Known? = store.pairing.first()?.let { store.known.first() }

    private suspend fun remember(change: (Known?) -> Known?) {
        val before = store.known.first()
        store.know(change)
        if (store.known.first() != before) show()
    }

    suspend fun show() = ClockWidget.draw(context, store.pairing.first() != null, known())

    private suspend fun ask(question: suspend (ClockApi) -> Unit): Boolean {
        val pairing = store.pairing.first() ?: return false
        return try {
            withTimeout(PATIENCE_MS) {
                try {
                    question(ClockApi(pairing.address, pairing.token))
                } catch (e: IOException) {
                    if (e is Refusal) throw e
                    // The router may have given it another address.
                    val address = Discovery(context).find(pairing.mac)?.takeIf { it != pairing.address } ?: throw e
                    store.saveAddress(address)
                    question(ClockApi(address, pairing.token))
                }
            }
            true
        } catch (_: IOException) {
            false
        } catch (_: TimeoutCancellationException) {
            false
        }
    }

    companion object {
        private const val PATIENCE_MS = 12_000L
        private val lock = Mutex()  // quick taps are sent in order

        /** The levels of the widget, in percent. They are closer together at the bottom, where the evenings are. */
        val LEVELS = listOf(5, 15, 30, 50, 75, 100)

        fun power(on: Boolean) = buildJsonObject { put("on", JsonPrimitive(on)) }

        /** Choosing a light or a scene also turns the clock on: otherwise nothing would happen. */
        fun brightness(percent: Int) = JsonObject(power(true) + ("brightness" to JsonPrimitive(percent)))
        fun scene(scene: Scene) = JsonObject(power(true) + ("scene" to ProtocolJson.encodeToJsonElement(scene)))

        fun Settings.with(patch: JsonObject): Settings =
            ProtocolJson.decodeFromJsonElement(Settings.serializer(), JsonObject(ProtocolJson.encodeToJsonElement(this).jsonObject + patch))
    }
}

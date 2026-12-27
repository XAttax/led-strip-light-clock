package io.github.xattax.ledclock.data

import android.content.Context
import androidx.datastore.preferences.core.edit
import androidx.datastore.preferences.core.intPreferencesKey
import androidx.datastore.preferences.core.stringPreferencesKey
import androidx.datastore.preferences.preferencesDataStore
import io.github.xattax.ledclock.model.ProtocolJson
import io.github.xattax.ledclock.model.Scene
import io.github.xattax.ledclock.model.Settings
import kotlinx.coroutines.flow.map
import kotlinx.serialization.Serializable

private val Context.preferences by preferencesDataStore("clock")

/** The clock that this phone is paired with. */
data class Pairing(val address: String, val mac: String, val token: String)

/** `scenes`: the ones of the user first. */
@Serializable
data class Known(val settings: Settings, val scenes: List<Scene> = emptyList())

class Store(private val context: Context) {
    val pairing = context.preferences.data.map { p ->
        val token = p[TOKEN] ?: return@map null
        Pairing(p[ADDRESS].orEmpty(), p[MAC].orEmpty(), token)
    }

    /** How long the last countdown was, in seconds. */
    val lastTimer = context.preferences.data.map { it[TIMER] }

    suspend fun saveTimer(seconds: Int) {
        context.preferences.edit { it[TIMER] = seconds }
    }

    /** What the clock last said, for what shows it without a connection. */
    val known = context.preferences.data.map { p ->
        p[KNOWN]?.let { runCatching { ProtocolJson.decodeFromString<Known>(it) }.getOrNull() }
    }

    /** Changes it, unless the clock has been forgotten meanwhile. */
    suspend fun know(change: (Known?) -> Known?) {
        context.preferences.edit { p ->
            if (p[TOKEN] == null) return@edit
            val old = p[KNOWN]?.let { runCatching { ProtocolJson.decodeFromString<Known>(it) }.getOrNull() }
            change(old)?.let { p[KNOWN] = ProtocolJson.encodeToString(it) }
        }
    }

    suspend fun save(pairing: Pairing) {
        context.preferences.edit {
            it[ADDRESS] = pairing.address
            it[MAC] = pairing.mac
            it[TOKEN] = pairing.token
        }
    }

    suspend fun saveAddress(address: String) {
        context.preferences.edit { it[ADDRESS] = address }
    }

    suspend fun forget() {
        context.preferences.edit { it.clear() }
    }

    private companion object {
        val ADDRESS = stringPreferencesKey("address")
        val MAC = stringPreferencesKey("mac")
        val TOKEN = stringPreferencesKey("token")
        val TIMER = intPreferencesKey("timer")
        val KNOWN = stringPreferencesKey("known")
    }
}

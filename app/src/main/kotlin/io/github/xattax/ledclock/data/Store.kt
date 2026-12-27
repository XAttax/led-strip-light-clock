package io.github.xattax.ledclock.data

import android.content.Context
import androidx.datastore.preferences.core.edit
import androidx.datastore.preferences.core.intPreferencesKey
import androidx.datastore.preferences.core.stringPreferencesKey
import androidx.datastore.preferences.preferencesDataStore
import kotlinx.coroutines.flow.map

private val Context.preferences by preferencesDataStore("clock")

/** The clock that this phone is paired with. */
data class Pairing(val address: String, val mac: String, val token: String)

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
    }
}

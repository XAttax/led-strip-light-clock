package io.github.xattax.ledclock.data

import android.Manifest
import android.content.Context
import android.content.pm.PackageManager
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import android.os.Build
import java.net.Inet4Address
import kotlinx.coroutines.channels.awaitClose
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.callbackFlow
import kotlinx.coroutines.flow.firstOrNull
import kotlinx.coroutines.withTimeoutOrNull

data class FoundClock(val address: String, val mac: String, val version: String)

/** Finds the clock on the home network, where it announces itself as "_ledclock._tcp". */
class Discovery(private val context: Context) {

    val allowed
        get() = Build.VERSION.SDK_INT < 37 ||
            context.checkSelfPermission(Manifest.permission.ACCESS_LOCAL_NETWORK) == PackageManager.PERMISSION_GRANTED

    fun search(): Flow<FoundClock> = callbackFlow {
        val nsd = context.getSystemService(NsdManager::class.java)
        val watchers = mutableListOf<NsdManager.ServiceInfoCallback>()

        fun watch(service: NsdServiceInfo) {
            val watcher = object : NsdManager.ServiceInfoCallback {
                override fun onServiceUpdated(info: NsdServiceInfo) {
                    val host = info.hostAddresses.firstOrNull { it is Inet4Address }?.hostAddress ?: return
                    fun text(key: String) = info.attributes[key]?.decodeToString().orEmpty()
                    trySend(FoundClock(host, text("mac"), text("version")))
                }

                override fun onServiceLost() = Unit
                override fun onServiceInfoCallbackRegistrationFailed(errorCode: Int) = Unit
                override fun onServiceInfoCallbackUnregistered() = Unit
            }
            watchers += watcher
            nsd.registerServiceInfoCallback(service, context.mainExecutor, watcher)
        }

        val listener = object : NsdManager.DiscoveryListener {
            override fun onServiceFound(service: NsdServiceInfo) = context.mainExecutor.execute { watch(service) }
            override fun onServiceLost(service: NsdServiceInfo) = Unit
            override fun onDiscoveryStarted(serviceType: String) = Unit
            override fun onDiscoveryStopped(serviceType: String) = Unit
            override fun onStopDiscoveryFailed(serviceType: String, errorCode: Int) = Unit
            override fun onStartDiscoveryFailed(serviceType: String, errorCode: Int) {
                close()
            }
        }
        nsd.discoverServices("_ledclock._tcp", NsdManager.PROTOCOL_DNS_SD, listener)
        awaitClose {
            quietly { nsd.stopServiceDiscovery(listener) }
            context.mainExecutor.execute { watchers.forEach { quietly { nsd.unregisterServiceInfoCallback(it) } } }
        }
    }

    /** The current address of a clock that we already know. */
    suspend fun find(mac: String): String? {
        if (!allowed) return null
        return withTimeoutOrNull(5_000) { search().firstOrNull { it.mac.equals(mac, ignoreCase = true) }?.address }
    }

    /** Android throws when asked to stop something that has not started, which happens when leaving quickly. */
    private fun quietly(action: () -> Unit) {
        try {
            action()
        } catch (_: IllegalArgumentException) {
        }
    }
}

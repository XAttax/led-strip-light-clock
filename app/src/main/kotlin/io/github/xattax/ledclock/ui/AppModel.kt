package io.github.xattax.ledclock.ui

import android.app.Application
import android.os.Build
import android.provider.Settings.Global
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import io.github.xattax.ledclock.data.Clock
import io.github.xattax.ledclock.data.ClockApi
import io.github.xattax.ledclock.data.DemoClock
import io.github.xattax.ledclock.data.Discovery
import io.github.xattax.ledclock.data.FoundClock
import io.github.xattax.ledclock.data.Pairing
import io.github.xattax.ledclock.data.Refusal
import io.github.xattax.ledclock.data.RemoteClock
import io.github.xattax.ledclock.data.Store
import io.github.xattax.ledclock.model.Scenes
import io.github.xattax.ledclock.quick.QuickControl
import io.github.xattax.ledclock.timer.PhoneTimer
import java.io.IOException
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.FlowPreview
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.SharingStarted
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.debounce
import kotlinx.coroutines.flow.emptyFlow
import kotlinx.coroutines.flow.filterNotNull
import kotlinx.coroutines.flow.flatMapLatest
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.flow.distinctUntilChangedBy
import kotlinx.coroutines.flow.stateIn
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.launch

sealed interface Stage {
    data object Loading : Stage
    data object Connecting : Stage
    data class Ready(val clock: Clock, val demo: Boolean) : Stage
}

/** Where the user is in the connection to their clock. */
sealed interface ConnectStep {
    data object Welcome : ConnectStep

    /** `late`: nothing has answered for a while. */
    data class Search(val found: List<FoundClock> = emptyList(), val late: Boolean = false, val error: String? = null) : ConnectStep

    /** The clock is showing a code. */
    data class Code(val address: String, val busy: Boolean = false, val error: String? = null, val expired: Boolean = false) :
        ConnectStep
}

@OptIn(ExperimentalCoroutinesApi::class, FlowPreview::class)
class AppModel(application: Application) : AndroidViewModel(application) {
    private val store = Store(application)
    private val demo = MutableStateFlow(false)
    val discovery = Discovery(application)

    val stage = combine(store.pairing.distinctUntilChangedBy { it?.token }, demo) { pairing, demo ->
        when {
            demo -> Stage.Ready(DemoClock(), demo = true)
            pairing != null -> Stage.Ready(remote(pairing), demo = false)
            else -> Stage.Connecting
        }
    }.stateIn(viewModelScope, SharingStarted.Eagerly, Stage.Loading)

    val step = MutableStateFlow<ConnectStep>(ConnectStep.Welcome)

    /** A sentence for the user, about something that did not work. */
    val message = MutableStateFlow<String?>(null)

    /** The user has touched the notification of a countdown. */
    val timerAsked = MutableStateFlow(false)

    /** In seconds. Many people always cook the same pasta. */
    val lastTimer = store.lastTimer.map { it ?: FIRST_TIMER }.stateIn(viewModelScope, SharingStarted.Eagerly, FIRST_TIMER)

    private var searching: Job? = null

    /** The widget follows what happens in the app. */
    private val quick = QuickControl(application)

    init {
        viewModelScope.launch {
            stage.flatMapLatest { (it as? Stage.Ready)?.takeIf { ready -> !ready.demo }?.clock?.settings ?: emptyFlow() }
                .filterNotNull()
                .debounce(400)
                .collect { quick.learn(it) }
        }
        val phone = PhoneTimer(application)
        viewModelScope.launch {
            stage.flatMapLatest { (it as? Stage.Ready)?.takeIf { ready -> !ready.demo }?.clock?.timer ?: emptyFlow() }
                .filterNotNull()
                .collect { phone.follow(it) }
        }
    }

    fun learn(scenes: Scenes) {
        viewModelScope.launch { quick.learn(scenes) }
    }

    fun rememberTimer(seconds: Int) {
        viewModelScope.launch { store.saveTimer(seconds) }
    }

    private fun remote(pairing: Pairing) = RemoteClock(pairing.address, pairing.token) {
        discovery.find(pairing.mac)?.also { store.saveAddress(it) }
    }

    fun setDemo(on: Boolean) {
        demo.value = on
        if (!on) step.value = ConnectStep.Welcome
    }

    fun search() {
        step.value = ConnectStep.Search()
        searching?.cancel()
        searching = viewModelScope.launch {
            launch {
                delay(7_000)
                updateSearch { it.copy(late = true) }
            }
            discovery.search().collect { clock ->
                updateSearch { search -> search.copy(found = search.found.filter { it.mac != clock.mac } + clock) }
            }
        }
    }

    private fun updateSearch(change: (ConnectStep.Search) -> ConnectStep.Search) =
        step.update { if (it is ConnectStep.Search) change(it) else it }

    fun backToWelcome() {
        searching?.cancel()
        step.value = ConnectStep.Welcome
    }

    /** Asks the clock to show a code. */
    fun askCode(address: String) {
        viewModelScope.launch {
            try {
                ClockApi(address).askCode()
                searching?.cancel()
                step.value = ConnectStep.Code(address)
            } catch (e: IOException) {
                val error = when ((e as? Refusal)?.status) {
                    null -> "Rien ne répond à cette adresse. L'horloge est-elle allumée, et ton téléphone sur le même WiFi ?"
                    429 -> "Trop d'essais. Attends une minute avant de recommencer."
                    404 -> "Cet appareil n'est pas l'horloge."
                    else -> "L'horloge a refusé (${e.message})."
                }
                step.update {
                    when (it) {
                        is ConnectStep.Search -> it.copy(error = error)
                        is ConnectStep.Code -> it.copy(busy = false, error = error, expired = true)
                        else -> it
                    }
                }
            } catch (_: IllegalArgumentException) {
                updateSearch { it.copy(error = "Cette adresse n'est pas valable. Exemple : 192.168.1.22") }
            }
        }
    }

    fun confirmCode(code: String) {
        val current = step.value as? ConnectStep.Code ?: return
        step.value = current.copy(busy = true, error = null)
        viewModelScope.launch {
            try {
                val token = ClockApi(current.address).confirmCode(code, phoneName())
                val mac = ClockApi(current.address).state().wifi.mac
                store.save(Pairing(current.address, mac, token))
                step.value = ConnectStep.Welcome
            } catch (e: IOException) {
                step.value = when ((e as? Refusal)?.status) {
                    403 -> current.copy(error = "Ce n'est pas le bon code.")
                    410 -> current.copy(error = "Ce code n'est plus valable.", expired = true)
                    429 -> current.copy(error = "Trop d'essais. Attends une minute.", expired = true)
                    else -> current.copy(error = "L'horloge ne répond plus.", expired = true)
                }
            }
        }
    }

    /** `Name` given by the user to the phone, else its model. */
    private fun phoneName(): String {
        val given = Global.getString(getApplication<Application>().contentResolver, Global.DEVICE_NAME)
        return (given ?: Build.MODEL).take(24)
    }

    /** Forgets the clock, and asks it to forget this phone. */
    fun forget(clock: Clock) {
        viewModelScope.launch {
            try {
                clock.unpair()
            } catch (_: IOException) {
                // The clock is out of reach: it will keep an entry that nobody uses.
            }
            store.forget()
            quick.show()
        }
    }

    companion object {
        const val FIRST_TIMER = 10 * 60
    }

    /** Runs something that needs the clock, and says so if it fails. */
    fun attempt(failure: String, action: suspend () -> Unit) {
        viewModelScope.launch {
            try {
                action()
            } catch (_: IOException) {
                message.value = failure
            }
        }
    }
}

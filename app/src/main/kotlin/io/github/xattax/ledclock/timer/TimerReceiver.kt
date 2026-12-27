package io.github.xattax.ledclock.timer

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.os.SystemClock
import android.widget.Toast
import io.github.xattax.ledclock.data.ClockApi
import io.github.xattax.ledclock.data.Refusal
import io.github.xattax.ledclock.data.Store
import java.io.IOException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.TimeoutCancellationException
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch
import kotlinx.coroutines.withTimeout

/** The end of a countdown, and the buttons of its notifications. The app may be closed. */
class TimerReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        val timer = PhoneTimer(context.applicationContext)
        when (val action = intent.action) {
            RING -> timer.ring()
            HUSH -> timer.giveUp()
            PAUSE, RESUME, EXTEND, STOP -> {
                if (action == STOP || action == EXTEND) timer.silence()  // at once, whatever the network does
                val pending = goAsync()
                CoroutineScope(Dispatchers.Main).launch {
                    try {
                        withTimeout(8_000) { tellClock(context, action, timer) }
                    } catch (e: IOException) {
                        // Nothing to stop or to pause any more: the user has got what they wanted.
                        if ((e as? Refusal)?.status != 409) complain(context)
                    } catch (_: TimeoutCancellationException) {
                        complain(context)
                    } finally {
                        pending.finish()
                    }
                }
            }
        }
    }

    private suspend fun tellClock(context: Context, action: String, timer: PhoneTimer) {
        val pairing = Store(context.applicationContext).pairing.first() ?: return
        val api = ClockApi(pairing.address, pairing.token)
        val report = when (action) {
            PAUSE -> api.pauseTimer(true)
            RESUME -> api.pauseTimer(false)
            EXTEND -> api.extendTimer(60)
            else -> api.stopTimer()
        }
        timer.follow(report.at(SystemClock.elapsedRealtime()))
    }

    private fun complain(context: Context) =
        Toast.makeText(context, "L'horloge ne répond pas", Toast.LENGTH_SHORT).show()

    companion object {
        const val RING = "ring"
        const val HUSH = "hush"
        const val PAUSE = "pause"
        const val RESUME = "resume"
        const val EXTEND = "extend"
        const val STOP = "stop"
    }
}

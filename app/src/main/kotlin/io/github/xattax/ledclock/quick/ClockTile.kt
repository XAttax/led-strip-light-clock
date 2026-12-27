package io.github.xattax.ledclock.quick

import android.app.PendingIntent
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.service.quicksettings.Tile
import android.service.quicksettings.TileService
import io.github.xattax.ledclock.MainActivity
import io.github.xattax.ledclock.data.Known
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.launch

/** The button of the quick settings: turns the clock on and off. A long press opens the app. */
class ClockTile : TileService() {
    private var showing: Job? = null

    override fun onStartListening() {
        showing = scope.launch {
            val quick = QuickControl(this@ClockTile)
            show(quick.known())
            if (quick.refresh()) show(quick.known())
        }
    }

    override fun onStopListening() {
        showing?.cancel()
    }

    override fun onClick() {
        scope.launch {  // goes on even if the panel is closed at once
            val quick = QuickControl(this@ClockTile)
            val known = quick.known()
            if (known == null) {
                val app = Intent(this@ClockTile, MainActivity::class.java)
                startActivityAndCollapse(PendingIntent.getActivity(this@ClockTile, 1, app, PendingIntent.FLAG_IMMUTABLE))
                return@launch
            }
            showing?.cancel()
            val on = !known.settings.on
            show(known.copy(settings = known.settings.copy(on = on)))
            quick.change(QuickControl.power(on))
            show(quick.known())
        }
    }

    private fun show(known: Known?) {
        val tile = qsTile ?: return
        val on = known?.settings?.on == true
        tile.state = if (on) Tile.STATE_ACTIVE else Tile.STATE_INACTIVE
        tile.subtitle = when {
            known == null -> "À connecter"
            on -> known.settings.scene.name.ifEmpty { "Allumée" }
            else -> "Éteinte"
        }
        tile.updateTile()
    }

    companion object {
        private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main)

        fun component(context: Context) = ComponentName(context, ClockTile::class.java)
    }
}

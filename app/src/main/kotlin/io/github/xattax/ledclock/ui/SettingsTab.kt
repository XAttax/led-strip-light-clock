package io.github.xattax.ledclock.ui

import android.app.StatusBarManager
import android.appwidget.AppWidgetManager
import android.graphics.drawable.Icon
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.awaitHorizontalTouchSlopOrCancellation
import androidx.compose.foundation.gestures.horizontalDrag
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import io.github.xattax.ledclock.R
import io.github.xattax.ledclock.data.Clock
import io.github.xattax.ledclock.model.Transitions
import io.github.xattax.ledclock.model.ClockState
import io.github.xattax.ledclock.model.Night as NightHours
import io.github.xattax.ledclock.quick.ClockTile
import io.github.xattax.ledclock.quick.ClockWidget
import java.io.IOException
import kotlin.math.roundToInt
import kotlinx.coroutines.delay

@Composable
fun SettingsTab(clock: Clock, demo: Boolean, onCalibrate: () -> Unit, onForget: () -> Unit, online: Boolean) {
    val stored by clock.settings.collectAsStateWithLifecycle()
    val mapped by clock.boxesMapped.collectAsStateWithLifecycle()
    val settings = stored ?: return
    val state by produceState<ClockState?>(null, clock, online) {
        while (online) {
            try {
                value = clock.state()
            } catch (_: IOException) {
                // The header already says that the clock is out of reach.
            }
            delay(3_000)
        }
    }
    var sure by remember { mutableStateOf(false) }
    if (sure) {
        LaunchedEffect(Unit) {
            delay(4_000)
            sure = false
        }
    }

    Column(
        Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(horizontal = 16.dp, vertical = 12.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        val timer by clock.timer.collectAsStateWithLifecycle()
        Section("Changement de chiffre") {
            Text(
                "Choisis une animation : l'horloge te la montre aussitôt.",
                Modifier.padding(top = 4.dp, bottom = 12.dp), style = Type.body, color = Night.dim,
            )
            TransitionGallery(
                if (timer == null) Transitions.old else Transitions.all, settings.transition,
                { value -> clock.edit { it.copy(transition = value) } },
            )
            if (timer == null) {
                Text(
                    "Six autres animations arrivent avec la version 2.2 de l'horloge.",
                    Modifier.padding(top = 12.dp), style = Type.small, color = Night.dim,
                )
            }
        }
        Section("La nuit") {
            SwitchRow(
                "Veilleuse", "Quand la pièce est sombre, l'heure reste à peine lumineuse et les vitrines s'éteignent.",
                settings.night.enabled, { on -> clock.edit { it.copy(night = it.night.copy(enabled = on)) } },
            )
            if (settings.night.enabled) {
                NightBar(settings.night, { night -> clock.edit { it.copy(night = night) } }, Modifier.padding(vertical = 8.dp))
                SwitchRow(
                    "En ambre", "Sinon, les chiffres gardent leurs couleurs.", settings.night.warm,
                    { on -> clock.edit { it.copy(night = it.night.copy(warm = on)) } },
                )
            }
        }
        Section("Les vitrines") {
            val boxLight = settings.boxLight
            boxLight.wave?.let { wave ->
                SwitchRow(
                    "La vague", "À chaque heure pile, une vague de lumière les traverse. Elle passe aussi quand tu l'actives ici.",
                    wave, { on -> clock.edit { it.copy(boxLight = it.boxLight.copy(wave = on)) } },
                )
            }
            boxLight.spotlight?.let { seconds ->
                SwitchRow(
                    "Mode musée", "Un projecteur va d'un objet à l'autre, les autres vitrines restent dans la pénombre.",
                    seconds > 0, { on -> clock.edit { it.copy(boxLight = it.boxLight.copy(spotlight = if (on) MUSEUM_SECONDS else 0)) } },
                )
                if (seconds > 0) {
                    Choice(
                        listOf(5, 10, 20, 60).map { it to if (it < 60) "$it s" else "1 min" }, seconds,
                        { value -> clock.edit { it.copy(boxLight = it.boxLight.copy(spotlight = value)) } },
                        Modifier.padding(vertical = 8.dp),
                    )
                }
            }
            Text(
                if (mapped) "L'horloge sait quelle LED éclaire quelle vitrine. Refais-le si tu as touché au câblage."
                else "L'horloge ne sait pas encore quelle LED éclaire quelle vitrine : deux minutes suffisent pour lui apprendre.",
                Modifier.padding(vertical = 8.dp), style = Type.body, color = Night.dim,
            )
            SegmentButton(if (mapped) "Recalibrer" else "Calibrer", onCalibrate, Modifier.fillMaxWidth(), strong = !mapped, enabled = online)
        }
        if (!demo) Section("Sans ouvrir l'app") { Shortcuts() }
        Section(if (demo) "La démonstration" else "État de l'horloge") {
            if (!demo) state?.let { Health(it) }
            SegmentButton(
                when {
                    demo -> "Connecter la vraie horloge"
                    sure -> "Toucher encore pour confirmer"
                    else -> "Oublier cette horloge"
                },
                { if (demo || sure) onForget() else sure = true },
                Modifier.fillMaxWidth().padding(top = 8.dp), strong = demo,
            )
        }
    }
}

/** Android asks the user to confirm, and puts them in place. */
@Composable
private fun Shortcuts() {
    val context = LocalContext.current
    Text(
        "Allume l'horloge, règle la lumière ou change d'ambiance depuis l'écran d'accueil et les réglages rapides du téléphone.",
        Modifier.padding(vertical = 8.dp), style = Type.body, color = Night.dim,
    )
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        SegmentButton(
            "Widget", { AppWidgetManager.getInstance(context).requestPinAppWidget(ClockWidget.component(context), null, null) },
            Modifier.weight(1f), strong = false, icon = Icons.plus,
        )
        SegmentButton(
            "Bouton rapide",
            {
                context.getSystemService(StatusBarManager::class.java).requestAddTileService(
                    ClockTile.component(context), "Horloge", Icon.createWithResource(context, R.drawable.ic_clock), context.mainExecutor, {},
                )
            },
            Modifier.weight(1.35f), strong = false, icon = Icons.plus,
        )
    }
}

@Composable
private fun Section(title: String, content: @Composable ColumnScope.() -> Unit) {
    Column(Modifier.fillMaxWidth().clip(PanelShape).background(Night.surface).padding(horizontal = 20.dp, vertical = 16.dp)) {
        Text(title, style = Type.title, color = Night.text)
        content()
    }
}

@Composable
private fun Health(state: ClockState) {
    val signal = when {
        state.wifi.rssi >= -60 -> "excellent"
        state.wifi.rssi >= -70 -> "bon"
        state.wifi.rssi >= -80 -> "faible"
        else -> "très faible"
    }
    val days = state.uptime / 86_400
    val hours = state.uptime / 3_600 % 24
    val minutes = state.uptime / 60 % 60
    val since = if (days > 0) "$days j $hours h" else if (hours > 0) "$hours h $minutes min" else "$minutes min"
    Fact("Allumée depuis", since)
    Fact("Signal WiFi", "$signal (${state.wifi.rssi} dBm)")
    Fact("Courant des chiffres", "%.1f A sur 4".format(state.light.amps) + if (state.light.limited) ", au maximum" else "")
    Fact("Adresse", state.wifi.ip)
    Fact("Version", state.version)
    state.boot.lastRollback?.let { Fact("Dernier retour arrière", it) }
}

@Composable
private fun Fact(name: String, value: String) {
    Row(Modifier.fillMaxWidth().padding(vertical = 6.dp).semantics(mergeDescendants = true) {}, Arrangement.SpaceBetween) {
        Text(name, style = Type.body, color = Night.dim)
        Text(value, style = Type.body, color = Night.text)
    }
}

fun hourText(minutes: Int) = "%d:%02d".format(minutes / 60 % 24, minutes % 60)

/** The 24 hours of a day, from noon to noon so that a night is in one piece. Both ends can be dragged. */
@Composable
fun NightBar(night: NightHours, onChange: (NightHours) -> Unit, modifier: Modifier = Modifier) {
    val haptics = LocalHapticFeedback.current
    val current by rememberUpdatedState(night)
    val change by rememberUpdatedState(onChange)
    fun place(minutes: Int) = (minutes + 720) % 1440 / 1440f

    Column(modifier.fillMaxWidth().semantics(mergeDescendants = true) {
        contentDescription = "Veilleuse de ${hourText(night.from)} à ${hourText(night.to)}"
    }) {
        Row(Modifier.fillMaxWidth(), Arrangement.SpaceBetween) {
            Text("De ${hourText(night.from)}", style = Type.label, color = Night.text)
            Text("à ${hourText(night.to)}", style = Type.label, color = Night.text)
        }
        Box(
            Modifier
                .fillMaxWidth()
                .padding(vertical = 8.dp)
                .height(48.dp)
                .clip(SegmentShape)
                .background(Night.raised)
                .pointerInput(Unit) {
                    awaitEachGesture {
                        val down = awaitFirstDown()
                        val at = down.position.x / size.width
                        val movesStart = kotlin.math.abs(at - place(current.from)) < kotlin.math.abs(at - place(current.to))
                        val start = awaitHorizontalTouchSlopOrCancellation(down.id) { move, _ -> move.consume() }
                            ?: return@awaitEachGesture
                        horizontalDrag(start.id) {
                            it.consume()
                            val step = (it.position.x / size.width * 96).roundToInt().coerceIn(0, 95)
                            val minutes = (step * 15 + 720) % 1440
                            val old = current
                            val new = if (movesStart) old.copy(from = minutes) else old.copy(to = minutes)
                            if (new != old && new.from != new.to) {
                                haptics.performHapticFeedback(HapticFeedbackType.SegmentFrequentTick)
                                change(new)
                            }
                        }
                    }
                }
                .drawBehind {
                    val from = place(night.from) * size.width
                    val to = place(night.to) * size.width
                    val amber = Color(0xFFFFB35C)
                    fun bar(a: Float, b: Float) = drawRect(amber.copy(alpha = .3f), Offset(a, 0f), Size(b - a, size.height))
                    if (from <= to) bar(from, to) else {
                        bar(from, size.width)
                        bar(0f, to)
                    }
                    for (hour in 1 until 8) {
                        val x = size.width * hour / 8
                        drawRect(Night.line, Offset(x, size.height * .36f), Size(1.dp.toPx(), size.height * .28f))
                    }
                    for (x in listOf(from, to)) {
                        drawRect(amber, Offset(x - 2.dp.toPx(), 0f), Size(4.dp.toPx(), size.height))
                    }
                },
        )
        Row(Modifier.fillMaxWidth(), Arrangement.SpaceBetween) {
            for (hour in listOf("12 h", "18 h", "minuit", "6 h", "12 h")) Text(hour, style = Type.small, color = Night.dim)
        }
    }
}

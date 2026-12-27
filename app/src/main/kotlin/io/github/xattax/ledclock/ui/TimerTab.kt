package io.github.xattax.ledclock.ui

import android.Manifest
import android.content.pm.PackageManager
import android.os.SystemClock
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.AnimatedContent
import androidx.compose.foundation.background
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import io.github.xattax.ledclock.data.Clock
import io.github.xattax.ledclock.model.Countdown
import io.github.xattax.ledclock.model.timerNumber
import io.github.xattax.ledclock.model.timerText
import io.github.xattax.ledclock.timer.PhoneTimer
import java.time.LocalTime
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

private val PRESETS_MIN = listOf(1, 3, 5, 10, 15, 20, 30, 45, 60, 90)

/** A countdown on the wall. The phone rings, since the clock cannot. */
@Composable
fun TimerTab(
    clock: Clock,
    demo: Boolean,
    /** The duration proposed at first, in seconds. */
    last: Int,
    onStarted: (seconds: Int) -> Unit,
    attempt: (String, suspend () -> Unit) -> Unit,
) {
    val timer by clock.timer.collectAsStateWithLifecycle()
    val countdown = timer
    if (countdown == null) {
        Column(Modifier.fillMaxSize().padding(24.dp), Arrangement.spacedBy(10.dp)) {
            Text("Bientôt sur ton mur", style = Type.title, color = Night.text)
            Text(
                "Le minuteur demande la version 2.2 du programme de l'horloge. Il apparaîtra ici dès qu'elle sera installée.",
                style = Type.body, color = Night.dim,
            )
        }
        return
    }

    val context = LocalContext.current
    fun mayRing() = context.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) == PackageManager.PERMISSION_GRANTED
    var rings by remember { mutableStateOf(mayRing()) }
    var refused by remember { mutableStateOf(false) }
    val permission = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { granted ->
        rings = granted
        refused = !granted
    }
    LaunchedEffect(countdown.state) { rings = mayRing() }

    fun start(seconds: Int) {
        if (!demo && !rings) permission.launch(Manifest.permission.POST_NOTIFICATIONS)
        attempt("Le minuteur n'a pas pu démarrer. Réessaie.") {
            clock.startTimer(seconds)
            onStarted(seconds)
        }
    }

    AnimatedContent(countdown.state == Countdown.State.Idle, contentKey = { it }) { idle ->
        Column(
            Modifier.fillMaxSize().padding(horizontal = 16.dp, vertical = 12.dp),
            Arrangement.spacedBy(12.dp), Alignment.CenterHorizontally,
        ) {
            if (idle) {
                Setting(last) { start(it) }
            } else {
                Counting(
                    countdown,
                    onPause = { paused -> attempt("L'horloge n'a pas répondu. Réessaie.") { clock.pauseTimer(paused) } },
                    onExtend = { attempt("L'horloge n'a pas répondu. Réessaie.") { clock.extendTimer(60) } },
                    onStop = { attempt("L'horloge n'a pas répondu. Réessaie.") { clock.stopTimer() } },
                )
            }
            if (!demo && refused && !rings) {
                Text(
                    "Ton téléphone ne sonnera pas : les notifications de l'app sont bloquées.",
                    style = Type.small, color = Night.alert, textAlign = TextAlign.Center,
                )
                Chip("Les autoriser", false, { openAppSettings(context) })
            }
        }
    }
}

@Composable
private fun ColumnScope.Setting(last: Int, onStart: (Int) -> Unit) {
    val scope = rememberCoroutineScope()
    val hours = rememberWheel(24, last / 3600)
    val minutes = rememberWheel(60, last / 60 % 60)
    val seconds = rememberWheel(12, last % 60, step = 5)
    val duration = hours.value * 3600 + minutes.value * 60 + seconds.value

    Spacer(Modifier.weight(1f))
    Box(Modifier.fillMaxWidth(), Alignment.Center) {
        val light = MaterialTheme.colorScheme.primary
        Box(
            Modifier.fillMaxWidth().height(60.dp).clip(SegmentShape).background(Night.surface).drawBehind {
                drawRect(Brush.verticalGradient(listOf(light.copy(alpha = .10f), light.copy(alpha = .24f), light.copy(alpha = .10f))))
            },
        )
        Row(Modifier.fillMaxWidth().padding(horizontal = 12.dp), verticalAlignment = Alignment.CenterVertically) {
            for ((wheel, name, unit) in listOf(Triple(hours, "Heures", "h"), Triple(minutes, "Minutes", "min"), Triple(seconds, "Secondes", "s"))) {
                Wheel(wheel, name, Modifier.weight(1f))
                val color = if (wheel.value == 0) Night.dim.copy(alpha = .5f) else Night.dim
                Text(unit, Modifier.width(34.dp).clearAndSetSemantics { }, style = Type.label, color = color)
            }
        }
    }
    Spacer(Modifier.weight(1f))
    Row(Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()), Arrangement.spacedBy(8.dp)) {
        for (preset in PRESETS_MIN) {
            val name = if (preset < 60) "$preset min" else if (preset % 60 == 0) "${preset / 60} h" else "${preset / 60} h ${preset % 60}"
            Chip(name, duration == preset * 60, {
                scope.launch { hours.show(preset / 60) }
                scope.launch { minutes.show(preset % 60) }
                scope.launch { seconds.show(0) }
            }, height = 44.dp)
        }
    }
    SegmentButton("Lancer", { onStart(duration) }, Modifier.fillMaxWidth(), enabled = duration > 0, icon = Icons.play)
}

@Composable
private fun ColumnScope.Counting(countdown: Countdown, onPause: (Boolean) -> Unit, onExtend: () -> Unit, onStop: () -> Unit) {
    var now by remember { mutableLongStateOf(SystemClock.elapsedRealtime()) }
    LaunchedEffect(countdown) {
        now = SystemClock.elapsedRealtime()
        while (countdown.state == Countdown.State.Running) {
            delay(50)
            now = SystemClock.elapsedRealtime()
        }
    }
    val done = countdown.state == Countdown.State.Done
    val paused = countdown.state == Countdown.State.Paused
    val left = countdown.leftMs(now)

    Spacer(Modifier.weight(1f))
    if (done) {
        Text("C'est l'heure !", style = Type.headline, color = Night.text)
    } else {
        Text(timerNumber(countdown.leftSeconds(now)), style = Type.huge, color = if (paused) Night.dim else Night.text)
    }
    Fuse(if (countdown.duration == 0) 0f else left / (countdown.duration * 1000f), paused)
    Text(
        when {
            done -> "Le minuteur de ${timerText(countdown.duration)} est terminé."
            paused -> "En pause"
            else -> "Fin à ${PhoneTimer.hour(LocalTime.now().plusNanos(left * 1_000_000))}"
        },
        style = Type.body, color = Night.dim,
    )
    Spacer(Modifier.weight(1f))
    Row(Modifier.fillMaxWidth(), Arrangement.spacedBy(8.dp)) {
        if (!done) {
            SegmentButton(
                if (paused) "Reprendre" else "Pause", { onPause(!paused) }, Modifier.weight(1f), strong = paused,
                icon = if (paused) Icons.play else Icons.pause,
            )
        }
        SegmentButton("1 min", onExtend, Modifier.weight(1f), strong = false, icon = Icons.plus)
    }
    SegmentButton("Arrêter", onStop, Modifier.fillMaxWidth(), strong = done, icon = Icons.close)
}

/** What is left of the countdown: a segment of the clock that burns down. */
@Composable
private fun Fuse(left: Float, paused: Boolean) {
    val light = MaterialTheme.colorScheme.primary
    Box(
        Modifier
            .fillMaxWidth()
            .height(20.dp)
            .semantics { contentDescription = "Reste ${(left * 100).toInt()} %" }
            .clip(SegmentShape)
            .background(Night.surface)
            .drawBehind {
                val end = size.width * left.coerceIn(0f, 1f)
                if (end <= 0) return@drawBehind
                val color = if (paused) light.copy(alpha = .35f) else light
                drawRect(Brush.horizontalGradient(listOf(color.copy(alpha = color.alpha * .45f), color), endX = end), size = Size(end, size.height))
                if (!paused) drawRect(lerp(light, Color.White, .6f), Offset(end - 4.dp.toPx(), 0f), Size(4.dp.toPx(), size.height))
            },
    )
}

package io.github.xattax.ledclock.ui

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.systemBarsPadding
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.repeatOnLifecycle
import io.github.xattax.ledclock.data.Clock
import io.github.xattax.ledclock.model.Geometry
import io.github.xattax.ledclock.model.Look
import kotlinx.coroutines.flow.MutableStateFlow

/** The clock lights one case after the other, the user touches the same one here. */
@Composable
fun CalibrationScreen(model: AppModel, clock: Clock, onDone: () -> Unit) {
    val owner = LocalLifecycleOwner.current
    LaunchedEffect(clock) { owner.repeatOnLifecycle(androidx.lifecycle.Lifecycle.State.STARTED) { clock.run() } }

    var order by remember { mutableStateOf(emptyList<Int>()) }
    var saving by remember { mutableStateOf(false) }
    LaunchedEffect(order.size) {
        if (order.size < Geometry.BOXES - 1) {
            model.attempt("L'horloge ne répond pas. Rapproche-toi du WiFi et recommence.") { clock.lightBox(order.size) }
        } else if (!saving) {
            // Only one case is left for the last LED.
            saving = true
            val last = (0 until Geometry.BOXES).first { it !in order }
            model.attempt("La calibration n'a pas pu être enregistrée. Recommence.") {
                clock.saveBoxOrder(order + last)
                model.message.value = "C'est noté : chaque vitrine a sa LED."
            }
            onDone()
        }
    }
    DisposableEffect(Unit) {
        onDispose { if (!saving) model.attempt("L'horloge ne répond pas.") { clock.lightBox(-1) } }
    }
    BackHandler(onBack = onDone)
    CalibrationContent(order, { order = it }, onDone)
}

@Composable
fun CalibrationContent(order: List<Int>, onOrder: (List<Int>) -> Unit, onCancel: () -> Unit) {
    val haptics = LocalHapticFeedback.current
    val look = remember { MutableStateFlow<Look?>(null) }
    LaunchedEffect(order) {
        look.value = Look().apply {
            boxLevel = .8f
            for (box in order) setBox(box, 1f, .85f, .69f)
        }
    }
    Column(Modifier.fillMaxSize().systemBarsPadding().padding(top = 72.dp)) {
        Twin(
            look, touch = Touch.Boxes,
            onTouch = { box, first ->
                if (!first || box in order || order.size >= Geometry.BOXES - 1) return@Twin
                haptics.performHapticFeedback(HapticFeedbackType.Confirm)
                onOrder(order + box)
            },
        )
        Column(Modifier.weight(1f).padding(24.dp), Arrangement.spacedBy(12.dp)) {
            Text("Quelle vitrine est allumée ?", style = Type.headline, color = Night.text)
            Text(
                "Sur le mur, une seule vitrine est éclairée. Touche la même ici, et la suivante s'allumera.",
                style = Type.body, color = Night.dim,
            )
            Text("${order.size + 1} sur ${Geometry.BOXES}", style = Type.title, color = Night.oak)
        }
        Row(Modifier.fillMaxWidth().padding(16.dp), Arrangement.spacedBy(8.dp)) {
            SegmentButton("Arrêter", onCancel, Modifier.weight(1f), strong = false)
            SegmentButton(
                "Revenir", { onOrder(order.dropLast(1)) }, Modifier.weight(1f), strong = false, enabled = order.isNotEmpty(),
                icon = Icons.undo,
            )
        }
    }
}

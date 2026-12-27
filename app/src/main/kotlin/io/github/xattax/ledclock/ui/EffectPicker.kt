package io.github.xattax.ledclock.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.selection.selectable
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.withFrameMillis
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import io.github.xattax.ledclock.model.CaseEffects
import io.github.xattax.ledclock.model.Painter
import io.github.xattax.ledclock.model.Rgb

private val NAMES = mapOf(
    "steady" to "Fixe", "candle" to "Bougie", "water" to "Eau", "storm" to "Orage", "rainbow" to "Arc-en-ciel",
)

/** What a display case can do, each one playing in a tiny case. `color`: the one that the user has chosen, if there is one. */
@Composable
fun EffectPicker(selected: String?, color: Rgb?, onSelect: (String) -> Unit, modifier: Modifier = Modifier) {
    val haptics = LocalHapticFeedback.current
    val time = remember { mutableLongStateOf(0L) }
    LaunchedEffect(Unit) {
        val start = withFrameMillis { it }
        while (true) withFrameMillis { time.longValue = it - start }
    }
    Row(modifier.fillMaxWidth(), Arrangement.spacedBy(8.dp)) {
        for ((index, effect) in CaseEffects.all.withIndex()) {
            val active = effect == selected
            val name = NAMES[effect] ?: effect
            Column(
                Modifier
                    .weight(1f)
                    .clip(CutCornerSmall)
                    .selectable(active, role = Role.RadioButton) {
                        haptics.performHapticFeedback(HapticFeedbackType.SegmentTick)
                        onSelect(effect)
                    }
                    .semantics { contentDescription = "Effet $name" },
                horizontalAlignment = Alignment.CenterHorizontally,
            ) {
                Box(
                    Modifier
                        .fillMaxWidth()
                        .height(52.dp)
                        .clip(CutCornerSmall)
                        .background(Night.surface)
                        .border(if (active) 2.dp else 1.dp, if (active) Color.White else Night.line, CutCornerSmall)
                        .drawBehind {
                            val base = color ?: CaseEffects.typicalColor(effect)
                            val light = floatArrayOf(Painter.linear(base.r), Painter.linear(base.g), Painter.linear(base.b))
                            CaseEffects.apply(effect, light, 0, index, time.longValue)
                            val now = Color(Painter.srgb(light[0]), Painter.srgb(light[1]), Painter.srgb(light[2]))
                            drawRect(Brush.verticalGradient(listOf(now.copy(alpha = .8f), now.copy(alpha = .3f))))
                            drawRect(
                                Brush.radialGradient(
                                    listOf(now, now.copy(alpha = 0f)), Offset(size.width / 2, 0f), size.height * .95f,
                                ),
                            )
                        },
                )
                Text(name, Modifier.padding(top = 4.dp), style = Type.small, color = if (active) Night.text else Night.dim, maxLines = 1)
            }
        }
    }
}

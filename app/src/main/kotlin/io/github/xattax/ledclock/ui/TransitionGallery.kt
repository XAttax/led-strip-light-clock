package io.github.xattax.ledclock.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.selection.selectable
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.LongState
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.withFrameMillis
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.unit.dp
import io.github.xattax.ledclock.model.Geometry
import io.github.xattax.ledclock.model.TurningDigits

private val NAMES = mapOf(
    "fade" to "Fondu", "wipe" to "Balayage", "morph" to "Fluide", "roll" to "Rouleau", "comet" to "Comète",
    "sparkle" to "Étincelles", "neon" to "Néon", "surprise" to "Surprise", "none" to "Net",
)

/** Every way to go from a digit to the next, playing side by side. */
@Composable
fun TransitionGallery(names: List<String>, selected: String, onSelect: (String) -> Unit, modifier: Modifier = Modifier) {
    val haptics = LocalHapticFeedback.current
    val time = remember { mutableLongStateOf(0L) }
    LaunchedEffect(Unit) {
        val start = withFrameMillis { it }
        while (true) withFrameMillis { time.longValue = it - start }
    }
    Column(modifier, Arrangement.spacedBy(8.dp)) {
        for (row in names.chunked(3)) {
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                for (name in row) {
                    val active = name == selected
                    Column(
                        Modifier
                            .weight(1f)
                            .clip(PanelShape)
                            .background(if (active) Night.raised else Night.wall)
                            .border(2.dp, if (active) MaterialTheme.colorScheme.primary else Color.Transparent, PanelShape)
                            .selectable(active, role = Role.RadioButton) {
                                haptics.performHapticFeedback(HapticFeedbackType.SegmentTick)
                                onSelect(name)
                            }
                            .padding(top = 14.dp, bottom = 8.dp),
                        horizontalAlignment = Alignment.CenterHorizontally,
                    ) {
                        TurningDigit(name, time, Modifier.fillMaxWidth().height(76.dp))
                        Text(
                            NAMES[name] ?: name, Modifier.padding(top = 10.dp), style = Type.label,
                            color = if (active) Night.text else Night.dim, maxLines = 1,
                        )
                    }
                }
                repeat(3 - row.size) { Spacer(Modifier.weight(1f)) }
            }
        }
    }
}

private const val STEP_MS = 2_000L

/** A digit that counts, with the 63 LEDs of the real one. */
@Composable
private fun TurningDigit(transition: String, time: LongState, modifier: Modifier) {
    val digits = remember(transition) { TurningDigits() }
    val light = MaterialTheme.colorScheme.primary
    val off = lerp(Night.raised, Night.line, .6f)
    Canvas(modifier) {
        val ms = time.longValue
        val figure = (ms / STEP_MS % 10).toInt()
        digits.show(intArrayOf(0, 0, 0, figure), transition, ms)
        val side = size.height / 2.12f
        val origin = Offset((size.width - side) / 2, side * .06f)
        val gap = side * .07f  // the segments do not touch each other
        for (pass in 0..1) for (led in 0 until 7 * Geometry.LEDS_PER_SEGMENT) {  // the rightmost digit, 6 boxes away
            val glow = digits.light(led)
            val lit = maxOf(glow.amount, glow.spark)
            if ((pass == 0) != (lit < .02f)) continue
            val segment = Geometry.segments[led / Geometry.LEDS_PER_SEGMENT]
            val dx = (segment.toX - segment.fromX) / Geometry.LEDS_PER_SEGMENT
            val dy = (segment.toY - segment.fromY) / Geometry.LEDS_PER_SEGMENT
            fun shrink(x: Float, from: Float, to: Float) = if (from == to) 0f else (if (x < (from + to) / 2) gap else -gap) * kotlin.math.abs(x - (from + to) / 2) * 2
            val x = Geometry.ledX[led]
            val y = Geometry.ledY[led]
            val centre = origin + Offset(
                (x - 6) * side + shrink(x, segment.fromX, segment.toX), y * side + shrink(y, segment.fromY, segment.toY),
            )
            val half = Offset(dx, dy) * side * .42f
            val color = lerp(lerp(off, light, glow.amount), Color.White, glow.spark)
            drawLine(color, centre - half, centre + half, side * .13f, StrokeCap.Butt)
        }
    }
}

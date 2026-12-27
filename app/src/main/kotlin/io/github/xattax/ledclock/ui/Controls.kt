package io.github.xattax.ledclock.ui

import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.awaitHorizontalTouchSlopOrCancellation
import androidx.compose.foundation.gestures.horizontalDrag
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.selection.toggleable
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.semantics.ProgressBarRangeInfo
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.progressBarRangeInfo
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.setProgress
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import io.github.xattax.ledclock.model.Rgb
import kotlin.math.abs
import kotlin.math.roundToInt

/** A bar that lights up from the left, like a segment of the clock. */
@Composable
fun SegmentSlider(
    label: String,
    value: Int,
    onChange: (Int) -> Unit,
    modifier: Modifier = Modifier,
    enabled: Boolean = true,
    light: Color = MaterialTheme.colorScheme.primary,
    text: (Int) -> String = { "$it %" },
) {
    val haptics = LocalHapticFeedback.current
    val change by rememberUpdatedState(onChange)
    val current by rememberUpdatedState(value)
    val fill by animateFloatAsState(value / 100f)
    fun set(x: Float, width: Int) {
        val wanted = (x / width * 100).roundToInt().coerceIn(0, 100)
        if (wanted == current) return
        if (wanted / 10 != current / 10) haptics.performHapticFeedback(HapticFeedbackType.SegmentFrequentTick)
        change(wanted)
    }
    Box(
        modifier
            .fillMaxWidth()
            .height(52.dp)
            .semantics(mergeDescendants = true) {
                contentDescription = label
                stateDescription = text(value)
                progressBarRangeInfo = ProgressBarRangeInfo(value.toFloat(), 0f..100f, 19)
                setProgress {
                    onChange(it.roundToInt().coerceIn(0, 100))
                    true
                }
            }
            .clip(SegmentShape)
            .background(Night.surface)
            .pointerInput(enabled) {
                if (!enabled) return@pointerInput
                awaitEachGesture {
                    val down = awaitFirstDown()
                    // Vertical moves scroll the page: the slider only starts once it is sure.
                    val start = awaitHorizontalTouchSlopOrCancellation(down.id) { move, _ -> move.consume() }
                    if (start == null) {
                        val released = currentEvent.changes.firstOrNull { it.id == down.id }
                        if (released != null && !released.pressed && !released.isConsumed) set(down.position.x, size.width)
                        return@awaitEachGesture
                    }
                    set(start.position.x, size.width)
                    horizontalDrag(start.id) {
                        set(it.position.x, size.width)
                        it.consume()
                    }
                }
            }
            .drawBehind {
                val color = if (enabled) light else Night.line
                val end = size.width * fill
                if (end > 0) {
                    drawRect(
                        Brush.verticalGradient(listOf(color.copy(alpha = .34f), color.copy(alpha = .62f), color.copy(alpha = .34f))),
                        size = Size(end, size.height),
                    )
                    drawRect(lerp(color, Color.White, .45f), Offset(end - 3.dp.toPx(), 0f), Size(3.dp.toPx(), size.height))
                }
            },
    ) {
        Row(
            Modifier.fillMaxWidth().align(Alignment.Center).padding(horizontal = 22.dp).clearAndSetSemantics { },
            horizontalArrangement = Arrangement.SpaceBetween,
        ) {
            Text(label, style = Type.label, color = Night.text, maxLines = 1, overflow = TextOverflow.Ellipsis)
            Text(text(value), style = Type.label, color = Night.text)
        }
    }
}

/** Chooses one of a few things. */
@Composable
fun <T> Choice(options: List<Pair<T, String>>, selected: T, onSelect: (T) -> Unit, modifier: Modifier = Modifier) {
    val haptics = LocalHapticFeedback.current
    Row(modifier.fillMaxWidth().clip(SegmentShape).background(Night.surface).padding(4.dp)) {
        for ((value, name) in options) {
            val active = value == selected
            val back by animateColorAsState(if (active) Night.raised else Night.surface)
            val front by animateColorAsState(if (active) Night.text else Night.dim)
            Box(
                Modifier
                    .weight(1f)
                    .clip(SegmentShape)
                    .background(back)
                    .selectable(active, role = Role.RadioButton) {
                        haptics.performHapticFeedback(HapticFeedbackType.SegmentTick)
                        onSelect(value)
                    }
                    .heightIn(min = 44.dp)
                    .padding(horizontal = 6.dp),
                contentAlignment = Alignment.Center,
            ) { Text(name, style = Type.label, color = front, maxLines = 1) }
        }
    }
}

@Composable
fun SegmentButton(
    text: String,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
    strong: Boolean = true,
    enabled: Boolean = true,
    icon: ImageVector? = null,
) {
    val back = if (strong) MaterialTheme.colorScheme.primary else Night.raised
    val front = if (strong) Night.wall else Night.text
    Row(
        modifier
            .clip(SegmentShape)
            .background(if (enabled) back else Night.surface)
            .clickable(enabled, role = Role.Button, onClick = onClick)
            .heightIn(min = 52.dp)
            .padding(horizontal = 24.dp),
        horizontalArrangement = Arrangement.spacedBy(10.dp, Alignment.CenterHorizontally),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        val color = if (enabled) front else Night.dim
        if (icon != null) Icon(icon, null, Modifier.size(20.dp), tint = color)
        Text(text, style = Type.label, color = color, maxLines = 1)
    }
}

/** A short choice next to something else. */
@Composable
fun Chip(text: String, active: Boolean, onClick: () -> Unit, modifier: Modifier = Modifier, height: Dp = 40.dp) {
    val accent = MaterialTheme.colorScheme.primary
    val back by animateColorAsState(if (active) accent.copy(alpha = .22f).compositeOver(Night.wall) else Night.surface)
    Box(
        modifier
            .clip(SegmentShape)
            .background(back)
            .toggleable(active, role = Role.Checkbox) { onClick() }
            .heightIn(min = height)
            .padding(horizontal = 18.dp),
        contentAlignment = Alignment.Center,
    ) { Text(text, style = Type.label, color = if (active) Night.text else Night.dim, maxLines = 1) }
}

/** Something that goes on by itself: its light says at a glance whether it does. */
@Composable
fun LampButton(text: String, on: Boolean, onChange: (Boolean) -> Unit, modifier: Modifier = Modifier) {
    val haptics = LocalHapticFeedback.current
    val accent = MaterialTheme.colorScheme.primary
    val back by animateColorAsState(if (on) accent.copy(alpha = .3f).compositeOver(Night.wall) else Night.surface)
    val lamp by animateColorAsState(if (on) lerp(accent, Color.White, .3f) else Night.line)
    Column(
        modifier
            .clip(SegmentShape)
            .background(back)
            .toggleable(on, role = Role.Switch) {
                haptics.performHapticFeedback(if (it) HapticFeedbackType.ToggleOn else HapticFeedbackType.ToggleOff)
                onChange(it)
            }
            .height(52.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.spacedBy(5.dp, Alignment.CenterVertically),
    ) {
        Text(text, style = Type.label, color = if (on) Night.text else Night.dim, maxLines = 1)
        Box(Modifier.size(30.dp, 5.dp).clip(SegmentShape).background(lamp))
    }
}

private fun Color.compositeOver(back: Color) = lerp(back, copy(alpha = 1f), alpha)

/** An LED bar that is on or off. */
@Composable
fun Switch(on: Boolean, modifier: Modifier = Modifier) {
    val position by animateFloatAsState(if (on) 1f else 0f)
    val light = MaterialTheme.colorScheme.primary
    Canvas(modifier.size(52.dp, 28.dp)) {
        val track = SegmentShape.createOutline(size, layoutDirection, this)
        val path = (track as androidx.compose.ui.graphics.Outline.Generic).path
        drawPath(path, lerp(Night.raised, light, position * .4f))
        val knob = Size(22.dp.toPx(), 20.dp.toPx())
        val x = 4.dp.toPx() + (size.width - knob.width - 8.dp.toPx()) * position
        val bar = (SegmentShape.createOutline(knob, layoutDirection, this) as androidx.compose.ui.graphics.Outline.Generic).path
        bar.translate(Offset(x, (size.height - knob.height) / 2))
        drawPath(bar, lerp(Night.dim, lerp(light, Color.White, .5f), position))
    }
}

@Composable
fun SwitchRow(title: String, detail: String, on: Boolean, onChange: (Boolean) -> Unit, modifier: Modifier = Modifier) {
    val haptics = LocalHapticFeedback.current
    Row(
        modifier
            .fillMaxWidth()
            .toggleable(on, role = Role.Switch) {
                haptics.performHapticFeedback(if (it) HapticFeedbackType.ToggleOn else HapticFeedbackType.ToggleOff)
                onChange(it)
            }
            .padding(vertical = 12.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        Titled(title, detail)
        Switch(on)
    }
}

@Composable
fun RowScope.Titled(title: String, detail: String) {
    androidx.compose.foundation.layout.Column(Modifier.weight(1f)) {
        Text(title, style = Type.body, color = Night.text)
        if (detail.isNotEmpty()) Text(detail, style = Type.small, color = Night.dim)
    }
}

/** Every hue from left to right, vivid at the top and nearly white at the bottom. */
@Composable
fun ColorPad(color: Rgb?, onPick: (Rgb) -> Unit, modifier: Modifier = Modifier) {
    val haptics = LocalHapticFeedback.current
    val pick by rememberUpdatedState(onPick)
    var hue by remember { mutableFloatStateOf(0f) }
    var saturation by remember { mutableFloatStateOf(1f) }
    LaunchedEffect(color) {
        if (color == null || color == hsv(hue, saturation)) return@LaunchedEffect
        val hsv = FloatArray(3)
        android.graphics.Color.RGBToHSV(color.r, color.g, color.b, hsv)
        if (hsv[1] > .02f) hue = hsv[0] / 360
        saturation = hsv[1]
    }
    Canvas(
        modifier
            .fillMaxWidth()
            .semantics {
                contentDescription = "Palette de couleurs"
                stateDescription = color?.let(::nameOf) ?: "Plusieurs couleurs"
                progressBarRangeInfo = ProgressBarRangeInfo(hue, 0f..1f, 11)
                setProgress {
                    onPick(hsv(it.coerceIn(0f, 1f), saturation.coerceAtLeast(.7f)))
                    true
                }
            }
            .clip(PanelShape)
            .pointerInput(Unit) {
                awaitEachGesture {
                    fun move(at: Offset) {
                        val before = (hue * 12).toInt()
                        hue = (at.x / size.width).coerceIn(0f, .9999f)
                        saturation = (1 - at.y / size.height).coerceIn(0f, 1f).let { if (it > .94f) 1f else it / .94f }
                        if ((hue * 12).toInt() != before) haptics.performHapticFeedback(HapticFeedbackType.SegmentFrequentTick)
                        pick(hsv(hue, saturation))
                    }
                    val down = awaitFirstDown()
                    down.consume()
                    move(down.position)
                    while (true) {
                        val change = awaitPointerEvent().changes.firstOrNull { it.id == down.id && it.pressed } ?: break
                        change.consume()
                        move(change.position)
                    }
                }
            },
    ) {
        drawRect(Brush.horizontalGradient(List(13) { hsv(it / 12f, 1f).toColor() }))
        drawRect(Brush.verticalGradient(.06f to Color.White.copy(alpha = 0f), 1f to Color.White))
        if (color != null) {
            val y = if (saturation >= 1f) 0f else 1 - saturation * .94f
            val margin = 16.dp.toPx()
            drawThumb(
                Offset((hue * size.width).coerceIn(margin, size.width - margin), (y * size.height).coerceIn(margin, size.height - margin)),
                color.toColor(),
            )
        }
    }
}

private fun DrawScope.drawThumb(center: Offset, color: Color) {
    val r = 13.dp.toPx()
    val cut = r * .6f
    val path = Path().apply {
        moveTo(center.x - r + cut, center.y - r)
        lineTo(center.x + r - cut, center.y - r)
        lineTo(center.x + r, center.y - r + cut)
        lineTo(center.x + r, center.y + r - cut)
        lineTo(center.x + r - cut, center.y + r)
        lineTo(center.x - r + cut, center.y + r)
        lineTo(center.x - r, center.y + r - cut)
        lineTo(center.x - r, center.y - r + cut)
        close()
    }
    drawPath(path, color)
    drawPath(path, Color.Black.copy(alpha = .55f), style = Stroke(5.dp.toPx()))
    drawPath(path, Color.White, style = Stroke(2.5.dp.toPx()))
}

/** From candlelight to daylight, as these LEDs render them. */
private val WHITES = listOf(Rgb(0xffa552), Rgb(0xffc98f), Rgb(0xffe4c3), Rgb(0xffffff))
private val WHITE_NAMES = listOf("Bougie", "Chaud", "Neutre", "Froid")

private fun whiteAt(position: Float): Rgb {
    val scaled = position.coerceIn(0f, 1f) * (WHITES.size - 1)
    val index = scaled.toInt().coerceAtMost(WHITES.size - 2)
    val t = scaled - index
    val a = WHITES[index]
    val b = WHITES[index + 1]
    fun mix(from: Int, to: Int) = (from + (to - from) * t).roundToInt()
    return Rgb(mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b))
}

/** The position of a colour among the whites, if it is one. */
private fun positionOf(color: Rgb): Float? = (0..60).map { it / 60f }.minBy { distance(whiteAt(it), color) }
    .takeIf { distance(whiteAt(it), color) < 14 }

private fun distance(a: Rgb, b: Rgb) = abs(a.r - b.r) + abs(a.g - b.g) + abs(a.b - b.b)

@Composable
fun WhiteBar(color: Rgb?, onPick: (Rgb) -> Unit, modifier: Modifier = Modifier) {
    val haptics = LocalHapticFeedback.current
    val pick by rememberUpdatedState(onPick)
    val position = remember(color) { color?.let(::positionOf) }
    Box(
        modifier
            .fillMaxWidth()
            .height(48.dp)
            .semantics(mergeDescendants = true) {
                contentDescription = "Blancs"
                stateDescription = position?.let { WHITE_NAMES[(it * 3).roundToInt()] } ?: "Couleur"
                progressBarRangeInfo = ProgressBarRangeInfo(position ?: 0f, 0f..1f, 2)
                setProgress {
                    onPick(whiteAt(it))
                    true
                }
            }
            .clip(SegmentShape)
            .background(Brush.horizontalGradient(WHITES.map { it.toColor() }))
            .pointerInput(Unit) {
                awaitEachGesture {
                    var step = -1
                    fun move(x: Float) {
                        val raw = ((x / size.width - .12f) / .76f).coerceIn(0f, 1f)
                        // The four named whites attract the finger.
                        val nearest = (raw * 3).roundToInt()
                        val at = if (abs(raw * 3 - nearest) < .16f) nearest / 3f else raw
                        if (nearest != step && at * 3 == nearest.toFloat()) {
                            haptics.performHapticFeedback(HapticFeedbackType.SegmentTick)
                            step = nearest
                        }
                        pick(whiteAt(at))
                    }
                    val down = awaitFirstDown()
                    down.consume()
                    move(down.position.x)
                    while (true) {
                        val change = awaitPointerEvent().changes.firstOrNull { it.id == down.id && it.pressed } ?: break
                        change.consume()
                        move(change.position.x)
                    }
                }
            },
    ) {
        Row(Modifier.fillMaxWidth().align(Alignment.Center).clearAndSetSemantics { }) {
            for ((i, name) in WHITE_NAMES.withIndex()) {
                val active = position != null && (position * 3).roundToInt() == i
                Box(Modifier.weight(1f), contentAlignment = Alignment.Center) {
                    Text(name, style = Type.label, color = Night.wall.copy(alpha = if (active) 1f else .62f))
                }
            }
        }
        if (position != null) {
            Canvas(Modifier.matchParentSize()) {
                val x = size.width * (.12f + .76f * position)
                val half = 34.dp.toPx()
                drawRect(
                    Night.wall, Offset(x - half * .5f, size.height - 6.dp.toPx()), Size(half, 3.dp.toPx()),
                )
            }
        }
    }
}

/** A tiny display case, lit from the top. */
@Composable
fun CaseSwatch(color: Rgb, name: String, active: Boolean, onClick: () -> Unit, modifier: Modifier = Modifier) {
    val haptics = LocalHapticFeedback.current
    val shape = CutCornerSmall
    Box(
        modifier
            .size(48.dp)
            .clip(shape)
            .background(Night.surface)
            .border(if (active) 2.dp else 1.dp, if (active) Color.White else Night.line, shape)
            .selectable(active, role = Role.RadioButton) {
                haptics.performHapticFeedback(HapticFeedbackType.SegmentTick)
                onClick()
            }
            .semantics { contentDescription = name }
            .drawBehind {
                val light = color.toColor()
                if (color.value == 0) {
                    val m = size.width * .34f
                    drawLine(Night.dim, Offset(m, size.height - m), Offset(size.width - m, m), 2.dp.toPx())
                    return@drawBehind
                }
                drawRect(Brush.verticalGradient(listOf(light.copy(alpha = .75f), light.copy(alpha = .28f))))
                drawRect(
                    Brush.radialGradient(
                        listOf(light, light.copy(alpha = 0f)), center = Offset(size.width / 2, 0f), radius = size.height * .85f,
                    ),
                )
                drawOval(
                    lerp(light, Color.White, .75f),
                    Offset(size.width / 2 - 6.dp.toPx(), 4.dp.toPx()),
                    Size(12.dp.toPx(), 4.dp.toPx()),
                )
            },
    )
}

val CutCornerSmall = androidx.compose.foundation.shape.CutCornerShape(9.dp)

val PRESETS = listOf(
    Rgb(0xff2010) to "Rouge",
    Rgb(0xff6a18) to "Orange",
    Rgb(0xffb020) to "Ambre",
    Rgb(0x3ddc50) to "Vert",
    Rgb(0x1fd8c0) to "Turquoise",
    Rgb(0x00c2e4) to "Bleu glacier",
    Rgb(0x3c62ff) to "Bleu",
    Rgb(0x9a45ff) to "Violet",
    Rgb(0xff4fa8) to "Rose",
)

fun hsv(hue: Float, saturation: Float): Rgb =
    Rgb(android.graphics.Color.HSVToColor(floatArrayOf(hue.coerceIn(0f, 1f) * 360, saturation, 1f)) and 0xffffff)

/** A word for a colour, for screen readers. */
fun nameOf(color: Rgb): String {
    if (color.value == 0) return "Éteint"
    positionOf(color)?.let { return "Blanc " + WHITE_NAMES[(it * 3).roundToInt()].lowercase() }
    return PRESETS.minBy { distance(it.first, color) }.second
}

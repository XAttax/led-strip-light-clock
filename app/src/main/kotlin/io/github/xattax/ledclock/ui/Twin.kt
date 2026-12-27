package io.github.xattax.ledclock.ui

import android.animation.ValueAnimator
import android.content.Context
import android.hardware.Sensor
import android.hardware.SensorEvent
import android.hardware.SensorEventListener
import android.hardware.SensorManager
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.drawIntoCanvas
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.input.pointer.changedToUp
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.Layout
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.onClick
import androidx.compose.ui.semantics.role
import androidx.compose.ui.semantics.selected
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.Constraints
import androidx.compose.ui.unit.dp
import io.github.xattax.ledclock.model.BoxLight
import io.github.xattax.ledclock.model.Geometry
import io.github.xattax.ledclock.model.Look
import io.github.xattax.ledclock.model.Scene
import io.github.xattax.ledclock.model.SceneAnimation
import java.time.LocalTime
import kotlin.math.abs
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.channels.awaitClose
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.callbackFlow
import kotlinx.coroutines.flow.emptyFlow
import kotlinx.coroutines.flow.filterNotNull
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** What a touch on the twin designates. */
enum class Touch { None, Digits, Boxes }

/**
 * The clock, as it is right now on the wall. Tilting the phone shows the depth of its cases.
 *
 * `onTouch`: the digit (0 to 3, from the left) or the box (0 to 13) under the finger. `first` is false
 * while the finger slides over others.
 */
@Composable
fun Twin(
    look: Flow<Look?>,
    modifier: Modifier = Modifier,
    touch: Touch = Touch.None,
    selection: Set<Int> = emptySet(),
    onTouch: (index: Int, first: Boolean) -> Unit = { _, _ -> },
) {
    val context = LocalContext.current
    val renderer = remember { TwinRenderer() }
    val wood by produceState<Wood?>(null) { value = withContext(Dispatchers.Default) { Wood.oak } }
    var frame by remember { mutableIntStateOf(0) }

    LaunchedEffect(look) {
        val shown = Look()
        var target = shown
        var tilt = Offset.Zero
        val wake = Channel<Unit>(Channel.CONFLATED)
        launch {
            look.filterNotNull().collect {
                target = it
                wake.trySend(Unit)
            }
        }
        launch {
            tilts(context).collect {
                tilt = it
                wake.trySend(Unit)
            }
        }
        for (signal in wake) {
            var last = withFrameNanos { it }
            do {
                val moving = withFrameNanos { now ->
                    if (now - last < 12_000_000) return@withFrameNanos true  // 60 images per second are plenty
                    val seconds = (now - last) / 1e9f
                    last = now
                    val changing = shown.glide(target, seconds.coerceAtMost(.1f))
                    val wantedX = TwinRenderer.EYE_X + tilt.x
                    val wantedY = TwinRenderer.EYE_Y + tilt.y
                    renderer.eyeX += (wantedX - renderer.eyeX) * .2f
                    renderer.eyeY += (wantedY - renderer.eyeY) * .2f
                    renderer.update(shown)
                    frame++
                    changing || abs(wantedX - renderer.eyeX) + abs(wantedY - renderer.eyeY) > .01f
                }
            } while (moving)
        }
    }

    val marked by animateFloatAsState(if (selection.isEmpty()) 0f else 1f)
    val report by rememberUpdatedState(onTouch)
    Box(modifier.fillMaxWidth().aspectRatio(TwinRenderer.WIDTH / TwinRenderer.HEIGHT)) {
        Canvas(
            Modifier.matchParentSize().pointerInput(touch) {
                if (touch == Touch.None) return@pointerInput
                awaitEachGesture {
                    val down = awaitFirstDown()
                    var last = elementAt(down.position, size.width.toFloat(), touch) ?: return@awaitEachGesture
                    report(last, true)
                    down.consume()
                    while (true) {
                        val change = awaitPointerEvent().changes.firstOrNull { it.id == down.id } ?: break
                        if (change.changedToUp()) break
                        change.consume()
                        val now = elementAt(change.position, size.width.toFloat(), touch) ?: continue
                        if (now != last) report(now, false)
                        last = now
                    }
                }
            },
        ) {
            frame  // redraws when it changes
            renderer.wood = wood
            drawIntoCanvas { renderer.draw(it.nativeCanvas, size.width) }
            if (marked > 0f) selection.forEach { drawMark(it, touch, marked) }
        }
        if (touch != Touch.None) ScreenReaderElements(touch, selection, onTouch, Modifier.matchParentSize())
    }
}

private fun elementAt(position: Offset, width: Float, touch: Touch): Int? {
    val unit = width / TwinRenderer.WIDTH
    val x = position.x / unit - TwinRenderer.LEFT_MARGIN
    val y = position.y / unit - TwinRenderer.TOP_MARGIN
    if (x < -.5f || x > Geometry.COLUMNS + .5f || y < -.6f || y > Geometry.ROWS + .6f) return null
    val column = x.toInt().coerceIn(0, Geometry.COLUMNS - 1)
    val row = y.toInt().coerceIn(0, Geometry.ROWS - 1)
    if (touch == Touch.Boxes) return row * Geometry.COLUMNS + column
    // Between two digits, the nearest one wins.
    return ((x + .5f) / 2).toInt().coerceIn(0, Geometry.DIGITS - 1)
}

/** A thin outline with cut corners. */
private fun DrawScope.drawMark(index: Int, touch: Touch, alpha: Float) {
    val unit = size.width / TwinRenderer.WIDTH
    val inset = if (touch == Touch.Boxes) .13f else -.15f
    val left = if (touch == Touch.Boxes) (index % Geometry.COLUMNS).toFloat() else index * 2f
    val top = if (touch == Touch.Boxes) (index / Geometry.COLUMNS).toFloat() else 0f
    val height = if (touch == Touch.Boxes) 1f else 2f
    val x1 = (TwinRenderer.LEFT_MARGIN + left + inset) * unit
    val x2 = (TwinRenderer.LEFT_MARGIN + left + 1 - inset) * unit
    val y1 = (TwinRenderer.TOP_MARGIN + top + inset) * unit
    val y2 = (TwinRenderer.TOP_MARGIN + top + height - inset) * unit
    val cut = .12f * unit
    val path = Path().apply {
        moveTo(x1 + cut, y1)
        lineTo(x2 - cut, y1)
        lineTo(x2, y1 + cut)
        lineTo(x2, y2 - cut)
        lineTo(x2 - cut, y2)
        lineTo(x1 + cut, y2)
        lineTo(x1, y2 - cut)
        lineTo(x1, y1 + cut)
        close()
    }
    drawPath(path, Color.Black.copy(alpha = .5f * alpha), style = Stroke(5.dp.toPx()))
    drawPath(path, Color.White.copy(alpha = alpha), style = Stroke(2.dp.toPx()))
}

/** Invisible elements, so that a screen reader can explore the clock. */
@Composable
private fun ScreenReaderElements(touch: Touch, selection: Set<Int>, onTouch: (Int, Boolean) -> Unit, modifier: Modifier) {
    val count = if (touch == Touch.Boxes) Geometry.BOXES else Geometry.DIGITS
    Layout(
        modifier = modifier,
        content = {
            repeat(count) { index ->
                Box(
                    Modifier.semantics {
                        role = Role.Checkbox
                        selected = index in selection
                        contentDescription = if (touch == Touch.Boxes) boxName(index) else DIGIT_NAMES[index]
                        onClick {
                            onTouch(index, true)
                            true
                        }
                    },
                )
            }
        },
    ) { elements, constraints ->
        val unit = constraints.maxWidth / TwinRenderer.WIDTH
        val height = if (touch == Touch.Boxes) unit else 2 * unit
        val placed = elements.map { it.measure(Constraints.fixed(unit.toInt(), height.toInt())) }
        layout(constraints.maxWidth, constraints.maxHeight) {
            placed.forEachIndexed { i, element ->
                val column = if (touch == Touch.Boxes) i % Geometry.COLUMNS else i * 2
                val row = if (touch == Touch.Boxes) i / Geometry.COLUMNS else 0
                element.place(
                    ((TwinRenderer.LEFT_MARGIN + column) * unit).toInt(),
                    ((TwinRenderer.TOP_MARGIN + row) * unit).toInt(),
                )
            }
        }
    }
}

val DIGIT_NAMES = listOf("Dizaines d'heures", "Heures", "Dizaines de minutes", "Minutes")

fun boxName(box: Int) = "Vitrine ${box % Geometry.COLUMNS + 1}, " + if (box < Geometry.COLUMNS) "en haut" else "en bas"

/** A small clock playing a scene, drawn by the phone alone. */
@Composable
fun SceneThumbnail(scene: Scene, boxLight: BoxLight, modifier: Modifier = Modifier) {
    val renderer = remember { TwinRenderer() }
    val wood by produceState<Wood?>(null) { value = withContext(Dispatchers.Default) { Wood.oak } }
    var frame by remember { mutableIntStateOf(0) }
    LaunchedEffect(scene, boxLight) {
        val animation = SceneAnimation(scene, boxLight)
        val look = Look()
        while (true) {
            animation.draw(LocalTime.now().run { hour * 60 + minute }, look)
            withContext(Dispatchers.Default) { renderer.update(look) }
            frame++
            delay(66)
            animation.advance(.066f)
        }
    }
    Canvas(modifier.aspectRatio(TwinRenderer.WIDTH / TwinRenderer.HEIGHT)) {
        frame
        renderer.wood = wood
        drawIntoCanvas { renderer.draw(it.nativeCanvas, size.width, withHalo = false) }
    }
}

/** How far the eye has moved, in boxes, since the phone was last held still. */
private fun tilts(context: Context): Flow<Offset> {
    val sensors = context.getSystemService(SensorManager::class.java)
    val gravity = sensors?.getDefaultSensor(Sensor.TYPE_GRAVITY)
    if (gravity == null || !ValueAnimator.areAnimatorsEnabled()) return emptyFlow()
    return callbackFlow {
        val listener = object : SensorEventListener {
            private var restX = Float.NaN
            private var restY = 0f

            override fun onSensorChanged(event: SensorEvent) {
                val x = event.values[0]
                val y = event.values[1]
                if (restX.isNaN()) {
                    restX = x
                    restY = y
                }
                // However the phone is held, that becomes the front view after a few seconds.
                restX += (x - restX) * .012f
                restY += (y - restY) * .012f
                trySend(Offset(((x - restX) * .8f).coerceIn(-2.4f, 2.4f), ((restY - y) * .5f).coerceIn(-1.6f, 1f)))
            }

            override fun onAccuracyChanged(sensor: Sensor, accuracy: Int) = Unit
        }
        sensors.registerListener(listener, gravity, SensorManager.SENSOR_DELAY_UI)
        awaitClose { sensors.unregisterListener(listener) }
    }
}

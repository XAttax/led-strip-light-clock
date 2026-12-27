package io.github.xattax.ledclock.ui

import androidx.compose.foundation.gestures.snapping.SnapPosition
import androidx.compose.foundation.gestures.snapping.rememberSnapFlingBehavior
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListState
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.Stable
import androidx.compose.runtime.derivedStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.snapshotFlow
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.semantics.ProgressBarRangeInfo
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.progressBarRangeInfo
import androidx.compose.ui.semantics.setProgress
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.unit.dp
import kotlin.math.abs
import kotlin.math.roundToInt
import kotlinx.coroutines.flow.drop
import kotlinx.coroutines.launch

/** Numbers printed on a wheel that turns without end: 0, `step`, 2 x `step`... */
@Stable
class WheelState(val count: Int, val step: Int, internal val list: LazyListState) {
    /** Which item is in the middle, with a fraction while it turns. */
    internal val position by derivedStateOf {
        val info = list.layoutInfo
        val middle = (info.viewportStartOffset + info.viewportEndOffset) / 2f
        val nearest = info.visibleItemsInfo.minByOrNull { abs(it.offset + it.size / 2f - middle) }
        if (nearest == null) list.firstVisibleItemIndex + SIDE.toFloat()
        else nearest.index + (middle - nearest.offset - nearest.size / 2f) / nearest.size
    }

    val value by derivedStateOf { position.roundToInt().mod(count) * step }

    /** Turns to a value, by the shortest way. */
    suspend fun show(value: Int) {
        val here = position.roundToInt()
        val turn = (value / step - here.mod(count)).mod(count)
        list.animateScrollToItem(here + (if (turn > count / 2) turn - count else turn) - SIDE)
    }

    internal companion object {
        const val SIDE = 2  // numbers visible above and below
        const val TURNS = 2_000
    }
}

@Composable
fun rememberWheel(count: Int, value: Int, step: Int = 1): WheelState {
    val list = rememberSaveable(saver = LazyListState.Saver) {
        LazyListState(WheelState.TURNS / 2 * count + value / step - WheelState.SIDE)
    }
    return remember(list) { WheelState(count, step, list) }
}

@Composable
fun Wheel(state: WheelState, name: String, modifier: Modifier = Modifier) {
    val haptics = LocalHapticFeedback.current
    val scope = rememberCoroutineScope()
    LaunchedEffect(state) {
        snapshotFlow { state.value }.drop(1).collect { haptics.performHapticFeedback(HapticFeedbackType.SegmentFrequentTick) }
    }
    val value = state.value
    LazyColumn(
        modifier
            .height(ITEM * (2 * WheelState.SIDE + 1))
            .clearAndSetSemantics {
                contentDescription = name
                stateDescription = "$value"
                progressBarRangeInfo = ProgressBarRangeInfo(value.toFloat(), 0f..((state.count - 1) * state.step).toFloat(), state.count - 2)
                setProgress {
                    scope.launch { state.show((it / state.step).roundToInt().coerceIn(0, state.count - 1) * state.step) }
                    true
                }
            },
        state.list,
        flingBehavior = rememberSnapFlingBehavior(state.list, SnapPosition.Center),
    ) {
        items(WheelState.TURNS * state.count) { index ->
            val number = index % state.count * state.step
            Box(
                Modifier.fillMaxWidth().height(ITEM).graphicsLayer {
                    val far = abs(index - state.position).coerceAtMost(2.5f)
                    alpha = if (far < 1) 1 - far * .58f else .42f - (far - 1) * .27f
                    if (number == 0) alpha = alpha.coerceAtMost(.42f)  // counts for nothing: only the others stand out
                    scaleX = 1 - far * .17f
                    scaleY = scaleX
                },
                Alignment.Center,
            ) { Text("$number", style = Type.number, color = Night.text) }
        }
    }
}

private val ITEM = 60.dp

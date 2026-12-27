package io.github.xattax.ledclock.ui

import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInVertically
import androidx.compose.animation.slideOutVertically
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.semantics.LiveRegionMode
import androidx.compose.ui.semantics.liveRegion
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import kotlinx.coroutines.delay

@Composable
fun App(model: AppModel) {
    val stage by model.stage.collectAsStateWithLifecycle()
    ClockTheme {
        Box(Modifier.fillMaxSize().background(Night.wall)) {
            AnimatedContent(
                stage,
                transitionSpec = { fadeIn(tween(400)) togetherWith fadeOut(tween(200)) },
                contentKey = { it::class to (it as? Stage.Ready)?.clock },
            ) { now ->
                when (now) {
                    Stage.Loading -> Box(Modifier.fillMaxSize())
                    Stage.Connecting -> ConnectScreen(model)
                    is Stage.Ready -> HomeScreen(model, now.clock, now.demo)
                }
            }
            Message(model, Modifier.align(Alignment.BottomCenter))
        }
    }
}

@Composable
private fun Message(model: AppModel, modifier: Modifier) {
    val message by model.message.collectAsStateWithLifecycle()
    LaunchedEffect(message) {
        if (message == null) return@LaunchedEffect
        delay(5_000)
        model.message.value = null
    }
    AnimatedVisibility(
        message != null, modifier, enter = fadeIn() + slideInVertically { it }, exit = fadeOut() + slideOutVertically { it },
    ) {
        Text(
            message.orEmpty(),
            Modifier
                .navigationBarsPadding()
                .padding(start = 16.dp, end = 16.dp, bottom = 88.dp)
                .clip(PanelShape)
                .background(Night.raised)
                .padding(horizontal = 20.dp, vertical = 14.dp)
                .semantics { liveRegion = LiveRegionMode.Polite },
            style = Type.body,
            color = Night.text,
        )
    }
}

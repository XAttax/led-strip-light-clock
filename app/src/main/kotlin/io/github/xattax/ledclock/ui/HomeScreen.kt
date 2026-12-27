package io.github.xattax.ledclock.ui

import android.content.res.Configuration
import androidx.activity.compose.BackHandler
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.selection.toggleable
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.CompositingStrategy
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.semantics.LiveRegionMode
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.liveRegion
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.lifecycle.repeatOnLifecycle
import io.github.xattax.ledclock.data.Clock
import io.github.xattax.ledclock.data.Link
import io.github.xattax.ledclock.model.BuiltInScenes
import io.github.xattax.ledclock.model.Scene
import io.github.xattax.ledclock.model.Scenes
import io.github.xattax.ledclock.model.Settings
import java.io.IOException

enum class Tab(val title: String, val icon: ImageVector) {
    Colors("Couleurs", Icons.drop),
    Scenes("Ambiances", Icons.waves),
    Timer("Minuteur", Icons.hourglass),
    Settings("Réglages", Icons.sliders),
}

/** What the user has selected on the twin. */
data class Selection(val touch: Touch = Touch.Digits, val digits: Set<Int> = emptySet(), val boxes: Set<Int> = emptySet()) {
    val current get() = if (touch == Touch.Boxes) boxes else digits
    fun with(items: Set<Int>) = if (touch == Touch.Boxes) copy(boxes = items) else copy(digits = items)
}

@Composable
fun HomeScreen(model: AppModel, clock: Clock, demo: Boolean) {
    val owner = LocalLifecycleOwner.current
    LaunchedEffect(clock, owner) { owner.repeatOnLifecycle(Lifecycle.State.STARTED) { clock.run() } }
    val link by clock.link.collectAsStateWithLifecycle()

    var tab by rememberSaveable { mutableStateOf(Tab.Colors) }
    val lastTimer by model.lastTimer.collectAsStateWithLifecycle()
    val timerAsked by model.timerAsked.collectAsStateWithLifecycle()
    LaunchedEffect(timerAsked) {
        if (!timerAsked) return@LaunchedEffect
        tab = Tab.Timer
        model.timerAsked.value = false
    }
    var calibrating by rememberSaveable { mutableStateOf(false) }
    if (calibrating) {
        CalibrationScreen(model, clock) { calibrating = false }
        return
    }
    HomeContent(
        clock = clock,
        demo = demo,
        tab = tab,
        onTab = { tab = it },
        onPairAgain = { model.forget(clock) },
        attempt = model::attempt,
        networkAllowed = { model.discovery.allowed },
        lastTimer = lastTimer,
        onTimerStarted = model::rememberTimer,
    ) {
        SettingsTab(
            clock, demo,
            onCalibrate = { calibrating = true },
            onForget = { if (demo) model.setDemo(false) else model.forget(clock) },
            online = link == Link.Online,
        )
    }
}

@Composable
fun HomeContent(
    clock: Clock,
    demo: Boolean,
    tab: Tab,
    onTab: (Tab) -> Unit,
    onPairAgain: () -> Unit,
    attempt: (String, suspend () -> Unit) -> Unit,
    networkAllowed: () -> Boolean = { true },
    lastTimer: Int = AppModel.FIRST_TIMER,
    onTimerStarted: (Int) -> Unit = {},
    onScenes: (Scenes) -> Unit = {},
    settingsTab: @Composable () -> Unit,
) {
    val link by clock.link.collectAsStateWithLifecycle()
    val stored by clock.settings.collectAsStateWithLifecycle()
    var selection by remember { mutableStateOf(Selection()) }
    var editing by remember { mutableStateOf<Scene?>(null) }
    var scenes by remember(clock) { mutableStateOf(Scenes(BuiltInScenes.all)) }
    var refresh by remember { mutableStateOf(0) }
    LaunchedEffect(clock, link == Link.Online, refresh) {
        if (link != Link.Online) return@LaunchedEffect
        try {
            scenes = clock.scenes().also(onScenes)
        } catch (_: IOException) {
            // The built-in ones are already there. The rest comes with the next connection.
        }
    }
    BackHandler(tab != Tab.Colors && editing == null) { onTab(Tab.Colors) }
    BackHandler(tab == Tab.Colors && selection.current.isNotEmpty()) { selection = selection.with(emptySet()) }

    val settings = stored
    val accent by animateColorAsState(accentOf(settings), tween(500))
    ClockTheme(accent) {
        if (LocalConfiguration.current.orientation == Configuration.ORIENTATION_LANDSCAPE) {
            // The phone becomes a small copy of the clock.
            Box(Modifier.fillMaxSize().padding(24.dp), Alignment.Center) {
                Twin(clock.look, Modifier.semantics { contentDescription = "L'horloge en direct" })
            }
            return@ClockTheme
        }
        val lost = link == Link.Offline || link == Link.Unpaired
        val presence by animateFloatAsState(if (lost) .3f else 1f, tween(600))
        Column(Modifier.fillMaxSize().statusBarsPadding()) {
            Header(link, demo, settings, onPower = { on -> clock.edit { it.copy(on = on) } })
            val touch = if (tab == Tab.Colors && settings != null && !lost) selection.touch else Touch.None
            var adding by remember { mutableStateOf(true) }
            Twin(
                clock.look,
                Modifier.graphicsLayer {
                    alpha = presence
                    compositingStrategy = CompositingStrategy.ModulateAlpha  // keeps the glow beyond the edges
                },
                touch = touch, selection = selection.current,
                onTouch = { index, first ->
                    if (first) adding = index !in selection.current
                    selection = selection.with(if (adding) selection.current + index else selection.current - index)
                },
            )
            Trouble(link, networkAllowed, onPairAgain)
            Box(Modifier.weight(1f)) {
                if (settings == null) {
                    Waiting(link)
                } else {
                    AnimatedContent(tab, transitionSpec = { fadeIn(tween(220, 60)) togetherWith fadeOut(tween(90)) }) { now ->
                        when (now) {
                            Tab.Colors -> ColorsTab(settings, selection, { selection = it }, clock)
                            Tab.Scenes -> ScenesTab(
                                settings, scenes, clock, editing, { editing = it }, attempt, onChanged = { refresh++ },
                            )
                            Tab.Timer -> TimerTab(clock, demo, lastTimer, onTimerStarted, attempt)
                            Tab.Settings -> settingsTab()
                        }
                    }
                }
                if (lost && tab != Tab.Settings) Veil()
            }
            if (editing == null) Navigation(tab, onTab)
        }
    }
}

/** The interface takes the colour of the hours. */
private fun accentOf(settings: Settings?) = when {
    settings == null -> Night.oak
    else -> settings.scene.digits.colors.first().asAccent()
}

@Composable
private fun Header(link: Link, demo: Boolean, settings: Settings?, onPower: (Boolean) -> Unit) {
    val haptics = LocalHapticFeedback.current
    Row(
        Modifier.fillMaxWidth().padding(start = 24.dp, end = 16.dp, top = 8.dp, bottom = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            Text("Horloge", style = Type.title, color = Night.text)
            val status = when {
                demo -> "Démonstration, sans l'horloge"
                link == Link.Online -> if (settings?.on == false) "Éteinte" else "En direct"
                link == Link.Connecting -> "Connexion…"
                link == Link.Unpaired -> "Téléphone non reconnu"
                else -> "Hors de portée"
            }
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                val dot by animateColorAsState(if (link == Link.Online) MaterialTheme.colorScheme.primary else Night.line)
                Box(Modifier.size(14.dp, 5.dp).clip(SegmentShape).background(dot))
                Text(status, Modifier.semantics { liveRegion = LiveRegionMode.Polite }, style = Type.small, color = Night.dim)
            }
        }
        val on = settings?.on == true
        val back by animateColorAsState(if (on) MaterialTheme.colorScheme.primary.copy(alpha = .22f) else Night.surface)
        val front by animateColorAsState(if (on) MaterialTheme.colorScheme.primary else Night.dim)
        Box(
            Modifier
                .size(64.dp, 48.dp)
                .clip(SegmentShape)
                .background(back)
                .toggleable(on, enabled = settings != null && link == Link.Online, role = Role.Switch) {
                    haptics.performHapticFeedback(if (it) HapticFeedbackType.ToggleOn else HapticFeedbackType.ToggleOff)
                    onPower(it)
                }
                .semantics { contentDescription = "Allumer l'horloge" },
            contentAlignment = Alignment.Center,
        ) { Icon(Icons.power, null, Modifier.size(24.dp), tint = front) }
    }
}

@Composable
private fun Waiting(link: Link) {
    if (link != Link.Connecting) return
    Text("L'horloge répond…", Modifier.fillMaxWidth().padding(24.dp), style = Type.body, color = Night.dim)
}

/** Hides the controls that would do nothing, and stops touches. */
@Composable
private fun Veil() {
    Box(
        Modifier.fillMaxSize().background(Night.wall.copy(alpha = .78f)).clearAndSetSemantics { }.pointerInput(Unit) {
            awaitPointerEventScope { while (true) awaitPointerEvent().changes.forEach { it.consume() } }
        },
    )
}

/** Says what is wrong and what to do. */
@Composable
private fun Trouble(link: Link, networkAllowed: () -> Boolean, onPairAgain: () -> Unit) {
    if (link != Link.Offline && link != Link.Unpaired) return
    val context = LocalContext.current
    val allowed = networkAllowed()
    Column(
        Modifier
            .fillMaxWidth()
            .padding(horizontal = 16.dp, vertical = 8.dp)
            .clip(PanelShape)
            .background(Night.raised)
            .padding(20.dp),
        verticalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        Row(horizontalArrangement = Arrangement.spacedBy(12.dp), verticalAlignment = Alignment.CenterVertically) {
            Icon(Icons.wifiOff, null, Modifier.size(24.dp), tint = Night.alert)
            val title = when {
                link == Link.Unpaired -> "L'horloge a oublié ce téléphone"
                allowed -> "Je ne vois plus l'horloge"
                else -> "Je n'ai plus accès au réseau"
            }
            Text(title, style = Type.title)
        }
        if (link == Link.Offline && !allowed) {
            // Android takes permissions back from apps that are not used for a while.
            Text("Android a retiré l'autorisation « Appareils à proximité ». Rends-la à l'app.", style = Type.body, color = Night.dim)
            SegmentButton("Ouvrir les réglages", { openAppSettings(context) }, Modifier.fillMaxWidth())
        } else if (link == Link.Offline) {
            Text(
                "Est-elle branchée ? Ton téléphone est-il sur le WiFi de la maison ? Je réessaie tout seul.",
                style = Type.body, color = Night.dim,
            )
        } else {
            Text("Il faut les associer à nouveau, avec le code qu'elle affichera.", style = Type.body, color = Night.dim)
            SegmentButton("Associer à nouveau", onPairAgain, Modifier.fillMaxWidth())
        }
    }
}

@Composable
private fun Navigation(tab: Tab, onTab: (Tab) -> Unit) {
    Row(Modifier.fillMaxWidth().navigationBarsPadding().padding(horizontal = 12.dp).height(68.dp)) {
        for (item in Tab.entries) {
            val active = item == tab
            val color by animateColorAsState(if (active) Night.text else Night.dim)
            val bar by animateColorAsState(if (active) MaterialTheme.colorScheme.primary else Night.wall)
            Column(
                Modifier.weight(1f).height(68.dp).clip(PanelShape).selectable(active, role = Role.Tab) { onTab(item) },
                horizontalAlignment = Alignment.CenterHorizontally,
                verticalArrangement = Arrangement.spacedBy(3.dp, Alignment.CenterVertically),
            ) {
                Box(Modifier.size(36.dp, 5.dp).clip(SegmentShape).background(bar))
                Icon(item.icon, null, Modifier.size(24.dp), tint = color)
                Text(item.title, style = Type.small, color = color)
            }
        }
    }
}

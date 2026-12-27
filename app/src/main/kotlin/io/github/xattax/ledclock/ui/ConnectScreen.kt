package io.github.xattax.ledclock.ui

import android.Manifest
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.provider.Settings
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.systemBarsPadding
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.text.input.InputTransformation
import androidx.compose.foundation.text.input.TextFieldLineLimits
import androidx.compose.foundation.text.input.TextFieldState
import androidx.compose.foundation.text.input.clearText
import androidx.compose.foundation.text.input.maxLengthReject
import androidx.compose.foundation.text.input.rememberTextFieldState
import androidx.compose.foundation.text.input.then
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.runtime.snapshotFlow
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.semantics.LiveRegionMode
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.liveRegion
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import io.github.xattax.ledclock.data.FoundClock
import io.github.xattax.ledclock.model.BoxLight
import io.github.xattax.ledclock.model.BuiltInScenes
import io.github.xattax.ledclock.model.Geometry
import io.github.xattax.ledclock.model.Look
import io.github.xattax.ledclock.model.Rgb
import io.github.xattax.ledclock.model.SceneAnimation
import java.time.LocalTime
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow

@Composable
fun ConnectScreen(model: AppModel) {
    val step by model.step.collectAsStateWithLifecycle()
    ConnectContent(
        step = step,
        allowed = model.discovery.allowed,
        onDemo = { model.setDemo(true) },
        onSearch = model::search,
        onBack = model::backToWelcome,
        onAskCode = model::askCode,
        onCode = model::confirmCode,
    )
}

@Composable
fun ConnectContent(
    step: ConnectStep,
    allowed: Boolean,
    onDemo: () -> Unit,
    onSearch: () -> Unit,
    onBack: () -> Unit,
    onAskCode: (String) -> Unit,
    onCode: (String) -> Unit,
) {
    var refused by remember { mutableStateOf(false) }
    val permission = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { granted ->
        refused = !granted
        if (granted) onSearch()
    }
    BackHandler(step != ConnectStep.Welcome, onBack)

    Column(Modifier.fillMaxSize().systemBarsPadding().imePadding(), horizontalAlignment = Alignment.CenterHorizontally) {
        Twin(rememberShowcase(step), Modifier.padding(top = 56.dp))
        AnimatedContent(
            step,
            Modifier.weight(1f),
            transitionSpec = { fadeIn(tween(300, 100)) togetherWith fadeOut(tween(120)) },
            contentKey = { it::class },
        ) { now ->
            if (now == ConnectStep.Welcome) {
                Welcome(refused, onDemo) {
                    if (allowed || Build.VERSION.SDK_INT < 37) onSearch()
                    else permission.launch(Manifest.permission.ACCESS_LOCAL_NETWORK)
                }
                return@AnimatedContent
            }
            Column(
                Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(horizontal = 24.dp, vertical = 28.dp),
                verticalArrangement = Arrangement.spacedBy(16.dp),
            ) {
                if (now is ConnectStep.Search) Search(now, onAskCode)
                if (now is ConnectStep.Code) Code(now, onCode) { onAskCode(now.address) }
            }
        }
    }
}

/** The scenes of the clock, one after the other. While a code is expected, the twin waits like the real one. */
@Composable
private fun rememberShowcase(step: ConnectStep): MutableStateFlow<Look?> {
    val look = remember { MutableStateFlow<Look?>(null) }
    val waiting = step is ConnectStep.Code
    LaunchedEffect(waiting) {
        val white = BoxLight(colors = listOf(Rgb(0xffd9b0)))
        var index = 0
        while (true) {
            val animation = SceneAnimation(BuiltInScenes.all[(index + 1) % BuiltInScenes.all.size], white)
            repeat(if (index == 0) 90 else 75) {
                val next = Look()
                animation.advance(.066f)
                animation.draw(LocalTime.now().run { hour * 60 + minute }, next)
                if (waiting) {
                    next.digitLevel = .12f
                    next.boxLevel = 0f
                }
                look.value = next
                delay(66)
            }
            index++
        }
    }
    return look
}

@Composable
private fun Welcome(refused: Boolean, onDemo: () -> Unit, onConnect: () -> Unit) {
    val context = LocalContext.current
    Column(Modifier.fillMaxSize().padding(24.dp), Arrangement.spacedBy(16.dp)) {
        Spacer(Modifier.weight(1f))
        Text("Ton horloge,\ndans ta main", style = Type.headline.copy(fontSize = 40.sp, lineHeight = 44.sp), color = Night.text)
        if (refused) {
            Text(
                "Sans l'accès au réseau local, l'app ne peut pas joindre l'horloge. Autorise « Appareils à proximité » dans les " +
                    "réglages d'Android.",
                style = Type.body, color = Night.alert,
            )
            SegmentButton("Ouvrir les réglages", { openAppSettings(context) }, Modifier.fillMaxWidth(), strong = false)
        } else {
            Text(
                "Allume-la et connecte ton téléphone au même WiFi. Android te demandera l'accès au réseau local : il ne sert " +
                    "qu'à parler à l'horloge.",
                style = Type.body, color = Night.dim,
            )
        }
        Spacer(Modifier.height(8.dp))
        SegmentButton("Connecter mon horloge", onConnect, Modifier.fillMaxWidth())
        SegmentButton("Essayer sans l'horloge", onDemo, Modifier.fillMaxWidth(), strong = false)
    }
}

@Composable
private fun Search(step: ConnectStep.Search, onChoose: (String) -> Unit) {
    val field = rememberTextFieldState()
    val address = field.text.trim().toString()
    Text(if (step.found.isEmpty()) "Je cherche ton horloge" else "Je l'ai trouvée", style = Type.headline, color = Night.text)
    if (step.found.isEmpty()) Searching()
    for (clock in step.found) FoundRow(clock) { onChoose(clock.address) }
    step.error?.let { ErrorText(it) }
    if (step.late && step.found.isEmpty()) {
        Text(
            "Elle ne se montre pas. Vérifie qu'elle est allumée, ou tape son adresse :",
            style = Type.body, color = Night.dim,
        )
        Field(
            field, "192.168.1.22", KeyboardOptions(keyboardType = KeyboardType.Uri, imeAction = ImeAction.Go),
            onAction = { if (address.isNotEmpty()) onChoose(address) },
        )
        SegmentButton("Me connecter", { onChoose(address) }, Modifier.fillMaxWidth(), enabled = address.isNotEmpty())
    }
}

/** Where Android lets the user give permissions back. */
fun openAppSettings(context: Context) = context.startActivity(
    Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.fromParts("package", context.packageName, null)),
)

/** Seven cases that light up in turn. */
@Composable
private fun Searching() {
    val position by rememberInfiniteTransition().animateFloat(-1f, 7f, infiniteRepeatable(tween(1600), RepeatMode.Reverse))
    val light = MaterialTheme.colorScheme.primary
    Canvas(Modifier.fillMaxWidth().height(28.dp).semantics { contentDescription = "Recherche en cours" }) {
        val step = size.width / 7
        for (i in 0..6) {
            val near = (1 - kotlin.math.abs(position - i) / 2).coerceIn(0f, 1f)
            drawRoundRect(
                light.copy(alpha = .1f + .8f * near * near),
                topLeft = androidx.compose.ui.geometry.Offset(i * step + 3.dp.toPx(), 4.dp.toPx()),
                size = androidx.compose.ui.geometry.Size(step - 6.dp.toPx(), 6.dp.toPx()),
                cornerRadius = CornerRadius.Zero,
            )
        }
    }
}

@Composable
private fun FoundRow(clock: FoundClock, onClick: () -> Unit) {
    Row(
        Modifier.fillMaxWidth().clip(PanelShape).background(Night.surface).clickable(onClick = onClick).padding(20.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Titled("Horloge LED", clock.address)
        Text("Connecter", style = Type.label, color = MaterialTheme.colorScheme.primary)
    }
}

@Composable
private fun Code(step: ConnectStep.Code, onCode: (String) -> Unit, onNewCode: () -> Unit) {
    val field = rememberTextFieldState()
    val focus = remember { FocusRequester() }
    val haptics = LocalHapticFeedback.current
    val send by rememberUpdatedState(onCode)
    LaunchedEffect(Unit) {
        focus.requestFocus()
        snapshotFlow { field.text.toString() }.collect { if (it.length == 4) send(it) }
    }
    LaunchedEffect(step.error) {
        if (step.error == null) return@LaunchedEffect
        haptics.performHapticFeedback(HapticFeedbackType.Reject)
        field.clearText()
    }
    Text("Regarde l'horloge", style = Type.headline, color = Night.text)
    Text("Un code à 4 chiffres s'y affiche pendant une minute. Tape-le ici.", style = Type.body, color = Night.dim)
    BasicTextField(
        field,
        Modifier.fillMaxWidth().focusRequester(focus).semantics { contentDescription = "Code affiché par l'horloge" },
        enabled = !step.expired,
        inputTransformation = InputTransformation.maxLengthReject(4).then { if (!asCharSequence().all(Char::isDigit)) revertAllChanges() },
        keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.NumberPassword, imeAction = ImeAction.Done),
        lineLimits = TextFieldLineLimits.SingleLine,
        decorator = { input ->
            Box {
                Box(Modifier.size(1.dp)) { input() }  // the digits are drawn below instead
                CodeDigits(field.text.toString(), step)
            }
        },
    )
    step.error?.let { ErrorText(it) }
    if (step.expired) SegmentButton("Afficher un nouveau code", onNewCode, Modifier.fillMaxWidth())
}

@Composable
private fun CodeDigits(code: String, step: ConnectStep.Code) {
    Row(Modifier.fillMaxWidth(), Arrangement.spacedBy(14.dp, Alignment.CenterHorizontally)) {
        repeat(4) { i ->
            SegmentDigit(
                code.getOrNull(i)?.digitToInt() ?: -1,
                if (step.busy) Night.dim else MaterialTheme.colorScheme.primary,
                Modifier
                    .weight(1f)
                    .widthIn(max = 76.dp)
                    .clip(PanelShape)
                    .background(Night.surface)
                    .border(1.dp, if (i == code.length && !step.expired) Night.dim else Night.surface, PanelShape)
                    .height(112.dp)
                    .padding(18.dp),
            )
        }
    }
}

/** A figure drawn like on the clock. */
@Composable
fun SegmentDigit(figure: Int, light: Color, modifier: Modifier = Modifier) {
    Canvas(modifier) {
        val length = minOf(size.width, size.height / 2)
        val left = (size.width - length) / 2
        val top = (size.height - 2 * length) / 2
        val half = length * .085f
        val cut = half * .66f
        val figures = intArrayOf(figure, -1, -1, -1)
        for (index in 21 until 28) {  // the leftmost digit, whose x runs from 0 to 1
            val s = Geometry.segments[index]
            val lit = Geometry.isLit(index, figures)
            val x1 = left + minOf(s.fromX, s.toX) * length
            val y1 = top + minOf(s.fromY, s.toY) * length
            val g = length * .02f
            val path = Path().apply {
                if (s.horizontal) {
                    moveTo(x1 + g, y1 - half + cut)
                    lineTo(x1 + g + cut, y1 - half)
                    lineTo(x1 + length - g - cut, y1 - half)
                    lineTo(x1 + length - g, y1 - half + cut)
                    lineTo(x1 + length - g, y1 + half - cut)
                    lineTo(x1 + length - g - cut, y1 + half)
                    lineTo(x1 + g + cut, y1 + half)
                    lineTo(x1 + g, y1 + half - cut)
                } else {
                    moveTo(x1 - half + cut, y1 + g)
                    lineTo(x1 - half, y1 + g + cut)
                    lineTo(x1 - half, y1 + length - g - cut)
                    lineTo(x1 - half + cut, y1 + length - g)
                    lineTo(x1 + half - cut, y1 + length - g)
                    lineTo(x1 + half, y1 + length - g - cut)
                    lineTo(x1 + half, y1 + g + cut)
                    lineTo(x1 + half - cut, y1 + g)
                }
                close()
            }
            drawPath(path, if (lit) light else Night.raised)
        }
    }
}

@Composable
private fun ErrorText(text: String) =
    Text(text, Modifier.semantics { liveRegion = LiveRegionMode.Polite }, style = Type.body, color = Night.alert)

@Composable
fun Field(state: TextFieldState, hint: String, keyboard: KeyboardOptions = KeyboardOptions.Default, onAction: () -> Unit = {}) {
    BasicTextField(
        state,
        Modifier.fillMaxWidth(),
        textStyle = Type.title.copy(color = Night.text),
        cursorBrush = SolidColor(MaterialTheme.colorScheme.primary),
        lineLimits = TextFieldLineLimits.SingleLine,
        keyboardOptions = keyboard,
        onKeyboardAction = { hide ->
            onAction()
            hide()
        },
        decorator = { input ->
            Box(Modifier.clip(PanelShape).background(Night.surface).padding(horizontal = 20.dp, vertical = 16.dp)) {
                if (state.text.isEmpty()) Text(hint, style = Type.title, color = Night.dim.copy(alpha = .6f))
                input()
            }
        },
    )
}

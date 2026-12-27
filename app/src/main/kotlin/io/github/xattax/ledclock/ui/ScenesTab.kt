package io.github.xattax.ledclock.ui

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.GridItemSpan
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.lazy.grid.rememberLazyGridState
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.text.input.rememberTextFieldState
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.input.KeyboardCapitalization
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import io.github.xattax.ledclock.data.Clock
import io.github.xattax.ledclock.model.BoxLight
import io.github.xattax.ledclock.model.Layer
import io.github.xattax.ledclock.model.Painter
import io.github.xattax.ledclock.model.Scene
import io.github.xattax.ledclock.model.Scenes
import io.github.xattax.ledclock.model.Settings
import kotlin.math.roundToInt

private const val MAX_SAVED = 12

@Composable
fun ScenesTab(
    settings: Settings,
    scenes: Scenes,
    clock: Clock,
    editing: Scene?,
    onEdit: (Scene?) -> Unit,
    attempt: (String, suspend () -> Unit) -> Unit,
    onChanged: () -> Unit,
) {
    if (editing != null) {
        SceneEditor(editing, settings, clock, attempt, isNew = scenes.saved.none { it.id == editing.id }) { changed ->
            onEdit(null)
            if (changed) onChanged()
        }
        return
    }
    val haptics = LocalHapticFeedback.current
    val current = settings.scene
    val full = scenes.saved.size >= MAX_SAVED
    fun apply(scene: Scene) {
        haptics.performHapticFeedback(HapticFeedbackType.SegmentTick)
        clock.edit { it.copy(scene = scene) }
    }
    val grid = rememberLazyGridState()
    LaunchedEffect(scenes.saved.size) { grid.scrollToItem(0) }  // where a new scene appears
    LazyVerticalGrid(
        GridCells.Fixed(2),
        Modifier.fillMaxSize(),
        state = grid,
        contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 12.dp, bottom = 16.dp),
        horizontalArrangement = Arrangement.spacedBy(12.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        if (scenes.saved.isNotEmpty()) {
            item(span = { GridItemSpan(maxLineSpan) }) { Text("Les tiennes", style = Type.title, color = Night.text) }
            items(scenes.saved, key = { "saved-" + it.id }) { scene ->
                SceneTile(scene, settings.boxLight, scene.id == current.id, { apply(scene) }) {
                    IconAction(Icons.pencil, "Modifier ${scene.name}") {
                        apply(scene)
                        onEdit(scene)
                    }
                }
            }
            item(span = { GridItemSpan(maxLineSpan) }) { Text("De l'horloge", style = Type.title, color = Night.text) }
        }
        items(scenes.builtIn, key = { it.id }) { scene ->
            SceneTile(scene, settings.boxLight, scene.id == current.id, { apply(scene) })
        }
        item(span = { GridItemSpan(maxLineSpan) }) {
            Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
                SegmentButton(
                    if (full) "12 ambiances : supprimes-en une d'abord" else "Créer à partir de celle-ci",
                    { onEdit(current.copy(id = "a-" + System.currentTimeMillis().toString(36), name = "")) },
                    Modifier.fillMaxWidth(), strong = false, enabled = !full, icon = Icons.plus,
                )
                SwitchRow(
                    "Les vitrines suivent l'ambiance",
                    "Sinon, elles gardent la lumière que tu leur as donnée.",
                    settings.boxLight.followScene,
                    { on -> clock.edit { it.copy(boxLight = it.boxLight.copy(followScene = on)) } },
                )
            }
        }
    }
}

@Composable
private fun SceneTile(
    scene: Scene,
    boxLight: BoxLight,
    active: Boolean,
    onClick: () -> Unit,
    action: (@Composable () -> Unit)? = null,
) {
    Column(
        Modifier
            .clip(PanelShape)
            .background(Night.surface)
            .border(2.dp, if (active) MaterialTheme.colorScheme.primary else Color.Transparent, PanelShape)
            .selectable(active, role = Role.RadioButton, onClick = onClick),
    ) {
        SceneThumbnail(scene, boxLight, Modifier.fillMaxWidth())
        Row(Modifier.height(44.dp).padding(start = 16.dp, bottom = 4.dp), verticalAlignment = Alignment.CenterVertically) {
            Text(
                scene.name, Modifier.weight(1f), style = Type.label, color = Night.text, maxLines = 1,
                overflow = TextOverflow.Ellipsis,
            )
            action?.invoke()
        }
    }
}

@Composable
fun IconAction(icon: ImageVector, description: String, onClick: () -> Unit) {
    Box(
        Modifier.size(48.dp).clip(PanelShape).clickable(role = Role.Button, onClickLabel = description, onClick = onClick),
        contentAlignment = Alignment.Center,
    ) { Icon(icon, description, Modifier.size(22.dp), tint = Night.dim) }
}

private val EFFECT_NAMES = mapOf(
    "paint" to "Fixe", "gradient" to "Dégradé", "waves" to "Vagues", "aurora" to "Aurore",
    "embers" to "Braises", "candle" to "Bougie", "twinkle" to "Étincelles",
)

/** Every change shows on the wall at once. Leaving without saving puts back what was there. */
@Composable
private fun SceneEditor(
    initial: Scene,
    settings: Settings,
    clock: Clock,
    attempt: (String, suspend () -> Unit) -> Unit,
    isNew: Boolean,
    onDone: (changed: Boolean) -> Unit,
) {
    val before = remember { settings.scene }
    var draft by remember { mutableStateOf(initial) }
    var active by remember { mutableIntStateOf(0) }
    val name = rememberTextFieldState(initial.name)
    val layer = draft.digits

    fun change(next: Layer) {
        // The boxes, when they follow the scene, play the same thing.
        draft = draft.copy(digits = next, boxes = next)
        clock.edit { it.copy(scene = draft.copy(id = "", name = "")) }
    }

    fun cancel() {
        clock.edit { it.copy(scene = before) }
        onDone(false)
    }
    BackHandler { cancel() }

    val sliders = (if (layer.effect != Layer.PAINT) 64 else 0) + (if (layer.effect == "gradient") 64 else 0)
    FillingColumn(others = (300 + sliders + if (isNew) 0 else 64).dp, Modifier.imePadding().navigationBarsPadding()) { padHeight ->
        Field(name, "Nom de l'ambiance", KeyboardOptions(capitalization = KeyboardCapitalization.Sentences, imeAction = ImeAction.Done))
        Row(Modifier.horizontalScroll(rememberScrollState()), Arrangement.spacedBy(8.dp)) {
            for (effect in Painter.EFFECTS) {
                Chip(EFFECT_NAMES.getValue(effect), layer.effect == effect, { change(layer.copy(effect = effect)) })
            }
        }
        Row(
            Modifier.horizontalScroll(rememberScrollState()), Arrangement.spacedBy(8.dp), Alignment.CenterVertically,
        ) {
            layer.colors.forEachIndexed { i, color ->
                CaseSwatch(color, "Couleur ${i + 1}, ${nameOf(color)}", i == active, { active = i })
            }
            if (layer.colors.size < 6) {
                IconAction(Icons.plus, "Ajouter une couleur") {
                    active = layer.colors.size
                    change(layer.copy(colors = layer.colors + layer.colors.last()))
                }
            }
            if (layer.colors.size > 1) {
                IconAction(Icons.trash, "Retirer cette couleur") {
                    val index = active
                    active = (index - 1).coerceAtLeast(0)
                    change(layer.copy(colors = layer.colors.filterIndexed { i, _ -> i != index }))
                }
            }
        }
        ColorPad(
            layer.colors.getOrNull(active),
            { color -> change(layer.copy(colors = layer.colors.mapIndexed { i, old -> if (i == active) color else old })) },
            Modifier.height(padHeight),
        )
        if (layer.effect != Layer.PAINT) {
            SegmentSlider("Vitesse", layer.speed, { change(layer.copy(speed = it)) })
        }
        if (layer.effect == "gradient") {
            SegmentSlider(
                "Direction", (layer.angle / 3.6f).roundToInt(), { change(layer.copy(angle = (it * 3.6f).roundToInt() % 360)) },
                text = { "${(it * 3.6f).roundToInt() % 360}°" },
            )
        }
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            SegmentButton("Annuler", { cancel() }, Modifier.weight(1f), strong = false)
            SegmentButton("Enregistrer", {
                val scene = draft.copy(name = name.text.trim().take(24).toString().ifEmpty { "Sans nom" })
                clock.edit { it.copy(scene = scene) }
                attempt("L'ambiance n'a pas pu être enregistrée. Réessaie.") {
                    clock.save(scene)
                    onDone(true)
                }
            }, Modifier.weight(1f))
        }
        if (!isNew) {
            SegmentButton("Supprimer cette ambiance", {
                attempt("L'ambiance n'a pas pu être supprimée. Réessaie.") {
                    clock.delete(initial.id)
                    onDone(true)
                }
            }, Modifier.fillMaxWidth(), strong = false, icon = Icons.trash)
        }
    }
}

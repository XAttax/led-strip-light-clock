package io.github.xattax.ledclock.ui

import androidx.compose.animation.AnimatedContent
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import io.github.xattax.ledclock.data.Clock
import io.github.xattax.ledclock.model.Geometry
import io.github.xattax.ledclock.model.Rgb
import io.github.xattax.ledclock.model.Settings

/** Touch something on the clock, give it a colour. */
@Composable
fun ColorsTab(settings: Settings, selection: Selection, onSelect: (Selection) -> Unit, clock: Clock) {
    val boxes = selection.touch == Touch.Boxes
    val chosen = selection.current
    val shown = colorsOf(settings, clock, boxes)
    val targets = chosen.ifEmpty { shown.indices.toSet() }
    val color = targets.map { shown[it] }.distinct().singleOrNull()

    // Never hand this over as `::paint`: two references to a local function are equal even when the selection
    // they captured differs, so Compose would keep the first one, and paint what was selected before.
    fun paint(color: Rgb) = clock.edit { current ->
        if (boxes) current.copy(boxLight = current.boxLight.paint(chosen, color))
        else current.paintDigits(chosen.ifEmpty { (0 until Geometry.DIGITS).toSet() }, color, colorsOf(current, clock, false))
    }

    val room by clock.room.collectAsStateWithLifecycle()
    val effects = settings.boxLight.effects.takeIf { boxes }  // null: the firmware is too old
    FillingColumn(others = if (effects != null) 436.dp else if (boxes) 340.dp else 370.dp) { padHeight ->
        Choice(
            listOf(Touch.Digits to "Chiffres", Touch.Boxes to "Vitrines"), selection.touch,
            { onSelect(selection.copy(touch = it)) },
        )
        Row(
            Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()).heightIn(min = 40.dp),
            horizontalArrangement = Arrangement.spacedBy(8.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            for ((name, items) in if (boxes) BOX_GROUPS else DIGIT_GROUPS) {
                Chip(name, chosen == items, { onSelect(selection.with(items)) })
            }
            AnimatedContent(hint(settings, boxes, chosen)) { Text(it, Modifier.padding(horizontal = 8.dp), style = Type.small, color = Night.dim) }
        }
        ColorPad(color, { paint(it) }, Modifier.height(padHeight))
        WhiteBar(color, { paint(it) })
        Row(Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()), Arrangement.spacedBy(8.dp)) {
            if (boxes) CaseSwatch(Rgb(0), "Éteindre", color == Rgb(0), { paint(Rgb(0)) })
            for ((preset, name) in PRESETS) CaseSwatch(preset, name, color == preset, { paint(preset) })
        }
        if (effects != null) {
            val lives = targets.map { if (settings.boxLight.followScene) null else settings.boxLight.effectOf(it) }
            EffectPicker(lives.distinct().singleOrNull(), color?.takeIf { it.value != 0 }, { effect ->
                clock.edit { it.copy(boxLight = it.boxLight.animate(chosen, effect, colorsOf(it, clock, true))) }
            })
        }
        if (boxes) {
            val museum = settings.boxLight.spotlight
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                SegmentSlider(
                    if (museum == null) "Lumière des vitrines" else "Lumière", settings.boxBrightness,
                    { v -> clock.edit { it.copy(boxBrightness = v) } }, Modifier.weight(1f), light = color?.asAccent() ?: Night.oak,
                )
                if (museum != null) {
                    LampButton(
                        "Musée", museum > 0,
                        { on -> clock.edit { it.copy(boxLight = it.boxLight.copy(spotlight = if (on) MUSEUM_SECONDS else 0)) } },
                        Modifier.width(104.dp),
                    )
                }
            }
            if (museum != null && museum > 0) {
                Text(
                    "Musée : chaque objet est mis en lumière à son tour, $museum secondes.",
                    Modifier.padding(horizontal = 8.dp), style = Type.small, color = Night.dim,
                )
            }
        } else {
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                SegmentSlider(
                    "Luminosité", settings.brightness, { v -> clock.edit { it.copy(brightness = v) } }, Modifier.weight(1f),
                )
                LampButton("Auto", settings.autoBrightness, { on -> clock.edit { it.copy(autoBrightness = on) } }, Modifier.width(92.dp))
            }
            AnimatedContent(lightHint(settings.autoBrightness, room)) {
                Text(it, Modifier.padding(horizontal = 8.dp), style = Type.small, color = Night.dim)
            }
        }
    }
}

/** A page whose palette takes the height that the other controls leave, and that scrolls if there is not enough. */
@Composable
fun FillingColumn(others: Dp, modifier: Modifier = Modifier, content: @Composable ColumnScope.(padHeight: Dp) -> Unit) {
    BoxWithConstraints(modifier.fillMaxSize()) {
        val padHeight = (maxHeight - others).coerceIn(132.dp, 420.dp)
        Column(
            Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(horizontal = 16.dp, vertical = 12.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) { content(padHeight) }
    }
}

/** How long an object stays in the light, until the user chooses something else in the settings. */
const val MUSEUM_SECONDS = 10

private val DIGIT_GROUPS = listOf("Tout" to emptySet(), "Heures" to setOf(0, 1), "Minutes" to setOf(2, 3))
private val BOX_GROUPS = listOf(
    "Toutes" to emptySet(), "En haut" to (0..6).toSet(), "En bas" to (7..13).toSet(),
)

private fun hint(settings: Settings, boxes: Boolean, chosen: Set<Int>) = when {
    boxes && chosen.size == 1 -> boxName(chosen.first())
    boxes && chosen.isNotEmpty() -> "${chosen.size} vitrines"
    boxes && settings.boxLight.followScene -> "Elles suivent l'ambiance"
    boxes -> "ou touche-les sur l'horloge"
    chosen.size == 1 -> DIGIT_NAMES[chosen.first()]
    else -> "ou touche l'horloge"
}

/** What the clock makes of the light around it. Without this, nobody could tell that the automatic mode works. */
private fun lightHint(automatic: Boolean, room: String?) = when {
    room == "night" -> "Veilleuse : l'horloge retient ton réglage pour la nuit."
    !automatic -> "Fixe : ne suit plus la lumière de la pièce."
    room == "dark" -> "Pièce sombre : l'horloge retient ton réglage."
    room == "bright" -> "Plein jour : l'horloge retient ton réglage."
    room == "lit" -> "Pièce éclairée : l'horloge retient ton réglage."
    else -> "Suit la lumière de la pièce."
}

/** The colours of the 4 digits or of the 14 boxes. */
private fun colorsOf(settings: Settings, clock: Clock, boxes: Boolean): List<Rgb> {
    val look = clock.look.value
    if (!boxes) return settings.digitColors() ?: List(Geometry.DIGITS) { look?.digitColor(it) ?: Rgb(0xffffff) }
    if (!settings.boxLight.followScene || look == null) return settings.boxLight.all
    return List(Geometry.BOXES) { box ->
        fun channel(c: Int) = (look.boxes[box * 3 + c] * 255).toInt()
        Rgb(channel(0), channel(1), channel(2))
    }
}

package io.github.xattax.ledclock.ui

import android.graphics.Bitmap
import android.os.SystemClock
import androidx.activity.ComponentActivity
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.asAndroidBitmap
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.semantics.SemanticsActions
import androidx.compose.ui.test.captureToImage
import androidx.compose.ui.test.click
import androidx.compose.ui.test.junit4.v2.createAndroidComposeRule
import androidx.compose.ui.test.onNodeWithContentDescription
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.onRoot
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performSemanticsAction
import androidx.compose.ui.test.performTextInput
import androidx.compose.ui.test.performTouchInput
import androidx.compose.ui.test.swipeUp
import io.github.xattax.ledclock.data.Clock
import io.github.xattax.ledclock.data.DemoClock
import io.github.xattax.ledclock.data.FoundClock
import io.github.xattax.ledclock.data.Link
import io.github.xattax.ledclock.model.BoxLight
import io.github.xattax.ledclock.model.BuiltInScenes
import io.github.xattax.ledclock.model.Countdown
import io.github.xattax.ledclock.model.Rgb
import java.io.File
import java.time.LocalTime
import java.util.concurrent.TimeUnit
import org.junit.Assert.assertEquals
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import org.robolectric.shadows.ShadowSystemClock

/** Goes through every screen like a user would, and leaves pictures in build/pictures. */
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [36], qualifiers = "fr-w448dp-h998dp-xhdpi")
class ScreensTest {
    @get:Rule
    val rule = createAndroidComposeRule<ComponentActivity>()

    private val clock = DemoClock { LocalTime.of(21, 47) }

    private fun show(content: @Composable () -> Unit) {
        Wood.oak
        rule.mainClock.autoAdvance = false
        rule.setContent { ClockTheme { Box(Modifier.fillMaxSize().background(Night.wall)) { content() } } }
        settle()
    }

    private fun settle(ms: Long = 1500) {
        repeat((ms / 50).toInt()) {  // the clock of the phone goes along with the one of the animations
            ShadowSystemClock.advanceBy(50, TimeUnit.MILLISECONDS)
            rule.mainClock.advanceTimeBy(50)
        }
        rule.waitForIdle()
    }

    private fun picture(name: String) {
        File("build/pictures").mkdirs()
        File("build/pictures/$name.png").outputStream().use {
            rule.onRoot().captureToImage().asAndroidBitmap().compress(Bitmap.CompressFormat.PNG, 100, it)
        }
    }

    private fun home(first: Tab = Tab.Colors) = show {
        var tab by remember { mutableStateOf(first) }
        LaunchedEffect(Unit) { clock.run() }
        HomeContent(clock, demo = false, tab, { tab = it }, {}, { _, action -> kotlinx.coroutines.runBlocking { action() } }) {
            SettingsTab(clock, demo = false, {}, {}, online = true)
        }
    }

    private fun connect(step: ConnectStep) = show { ConnectContent(step, true, {}, {}, {}, {}, {}) }

    @Test
    fun colorsOfDigits() {
        home()
        picture("1-couleurs")
    }

    @Test
    fun colorsOfBoxes() {
        clock.edit { it.copy(scene = BuiltInScenes.all[1], boxLight = BoxLight(colors = listOf(Rgb(0xffc98f)))) }
        home()
        rule.onNodeWithText("Vitrines").performClick()
        settle(600)
        rule.onNodeWithContentDescription("Vitrine 3, en haut").performClick()
        rule.onNodeWithContentDescription("Vitrine 5, en bas").performClick()
        settle(600)
        rule.onNodeWithContentDescription("Vert").performClick()
        settle()
        picture("2-vitrines")
        val colors = clock.settings.value!!.boxLight.all
        assert(colors[2] == Rgb(0x3ddc50) && colors[11] == Rgb(0x3ddc50) && colors[0] == Rgb(0xffc98f)) { colors }
    }

    @Test
    fun livesOfTheBoxes() {
        clock.edit { it.copy(boxLight = it.boxLight.copy(colors = listOf(Rgb(0xffc98f)))) }
        home()
        rule.onNodeWithText("Vitrines").performClick()
        settle(600)
        for ((group, effect) in listOf("En haut" to "Bougie", "En bas" to "Eau")) {
            rule.onNodeWithText(group).performClick()
            settle(400)
            rule.onNodeWithContentDescription("Effet $effect").performClick()
            settle(400)
        }
        rule.onNodeWithContentDescription("Vitrine 7, en bas").performClick()
        settle()
        picture("2c-effets")
        assertEquals(List(7) { "candle" } + List(7) { "water" }, clock.settings.value!!.boxLight.effects)
        assertEquals(listOf(Rgb(0xffc98f)), clock.settings.value!!.boxLight.colors)
        rule.onNodeWithText("Toutes").performClick()
        settle(400)
        rule.onNodeWithContentDescription("Effet Fixe").performClick()
        rule.onNodeWithText("Musée").performClick()
        settle(3000)
        picture("2d-musee")
        assertEquals(10, clock.settings.value!!.boxLight.spotlight)
    }

    @Test
    fun waveAndMuseumInTheSettings() {
        home(Tab.Settings)
        fun touch(text: String) {
            rule.onNodeWithText(text).performSemanticsAction(SemanticsActions.OnClick)  // even when it is out of sight
            settle(400)
        }
        rule.onNodeWithText("Changement de chiffre").performTouchInput { swipeUp(centerY, centerY - 1600f, 400) }
        settle(2000)
        touch("La vague")
        assertEquals(false, clock.settings.value!!.boxLight.wave)
        touch("Mode musée")
        touch("20 s")
        assertEquals(20, clock.settings.value!!.boxLight.spotlight)
        touch("La vague")
        settle(500)
        picture("5c-vague")
        assertEquals(true, clock.settings.value!!.boxLight.wave)
    }

    /** The digits then the boxes, painted or not, as one line. */
    private fun painted(color: (Rgb) -> Boolean): String {
        val settings = clock.settings.value!!
        fun line(colors: List<Rgb>) = colors.joinToString("") { if (color(it)) "x" else "." }
        return line(settings.digitColors()!!) + " " + line(settings.boxLight.all)
    }

    @Test
    fun everyWayToPickAColourPaintsWhatIsSelected() {
        val blank = Rgb(0x010203)
        home()
        val ways = mapOf<String, () -> Unit>(
            "palette" to { rule.onNodeWithContentDescription("Palette de couleurs").performTouchInput { click(Offset(width * .4f, height * .3f)) } },
            "blancs" to { rule.onNodeWithContentDescription("Blancs").performTouchInput { click(Offset(width * .4f, height * .5f)) } },
            "pastille" to { rule.onNodeWithContentDescription("Vert").performClick() },
        )
        val none = ".".repeat(4) + " " + ".".repeat(14)
        val steps = listOf(
            Triple("Chiffres", "Heures", "xx.. .............."),
            Triple("Chiffres", "Minutes", "..xx .............."),
            Triple("Chiffres", "Tout", "xxxx .............."),
            Triple("Chiffres", "Heures", "xx.. .............."),
            Triple("Vitrines", "Toutes", ".... xxxxxxxxxxxxxx"),
            Triple("Vitrines", "En haut", ".... xxxxxxx......."),
            Triple("Vitrines", "En bas", ".... .......xxxxxxx"),
            Triple("Chiffres", "Minutes", "..xx .............."),
        )
        val wrong = mutableListOf<String>()
        for ((way, pick) in ways) for ((kind, group, expected) in steps) {
            rule.onNodeWithText(kind).performClick()
            settle(400)
            rule.onNodeWithText(group).performClick()
            settle(400)
            clock.edit { it.paintDigits((0..3).toSet(), blank, List(4) { blank }).copy(boxLight = BoxLight(colors = listOf(blank))) }
            settle(400)
            assertEquals(none, painted { it != blank })
            pick()
            settle(400)
            val result = painted { it != blank }
            if (result != expected) wrong += "$way, $kind/$group: $result instead of $expected"
        }
        assertEquals("", wrong.joinToString("\n"))
    }

    @Test
    fun paletteFollowsWhatIsTouchedOnTheClock() {
        home()
        for ((digit, name) in DIGIT_NAMES.withIndex()) {
            val before = clock.settings.value!!.digitColors()!!
            rule.onNodeWithContentDescription(name).performClick()
            settle(400)
            rule.onNodeWithContentDescription("Palette de couleurs").performTouchInput { click(Offset(width * (.15f + digit * .2f), 5f)) }
            settle(400)
            val after = clock.settings.value!!.digitColors()!!
            assertEquals(listOf(digit), (0..3).filter { before[it] != after[it] })
            rule.onNodeWithContentDescription(name).performClick()
            settle(400)
        }
    }

    @Test
    fun editorChangesTheChosenColour() {
        clock.edit { it.copy(scene = BuiltInScenes.all[2]) }
        home(Tab.Scenes)
        rule.onNodeWithText("Créer à partir de celle-ci").performClick()
        settle()
        for (index in listOf(1, 0, 2)) {
            val before = clock.settings.value!!.scene.digits.colors
            rule.onNodeWithContentDescription("Couleur ${index + 1}", substring = true).performClick()
            settle(400)
            rule.onNodeWithContentDescription("Palette de couleurs").performTouchInput { click(Offset(width * (.1f + index * .3f), height * .5f)) }
            settle(400)
            val after = clock.settings.value!!.scene.digits.colors
            assertEquals(listOf(index), before.indices.filter { before[it] != after[it] })
        }
        rule.onNodeWithText("Annuler").performClick()
        settle(400)
        assertEquals(BuiltInScenes.all[2], clock.settings.value!!.scene)
    }

    @Test
    fun scenes() {
        home(Tab.Scenes)
        rule.onNodeWithText("Aurore").performClick()
        settle(2500)
        picture("3-ambiances")
        assert(clock.settings.value!!.scene.id == "aurora")
    }

    @Test
    fun editor() {
        clock.edit { it.copy(scene = BuiltInScenes.all[2], boxLight = BoxLight(colors = listOf(Rgb(0xffffff)))) }
        home(Tab.Scenes)
        rule.onNodeWithText("Créer à partir de celle-ci").performClick()
        settle()
        picture("4-editeur")
        rule.onNodeWithText("Enregistrer").performClick()
        settle()
        picture("4b-ambiance-enregistree")
        assert(clock.settings.value!!.scene.name == "Sans nom")
    }

    @Test
    fun settings() {
        home(Tab.Settings)
        picture("5-reglages")
    }

    @Test
    fun transitions() {
        home(Tab.Settings)
        picture("5b-animations")  // they only turn when they are drawn
        settle(950)
        picture("5b-animations")
        settle(400)
        picture("5b-animations")
        for ((name, id) in listOf("Comète" to "comet", "Net" to "none", "Surprise" to "surprise")) {
            rule.onNodeWithText(name).performClick()
            settle(300)
            assertEquals(id, clock.settings.value!!.transition)
        }
    }

    @Test
    fun automaticBrightnessCanBeTurnedOffAndOn() {
        home(Tab.Colors)
        for (expected in listOf(false, true, false)) {
            rule.onNodeWithText("Auto").performClick()
            settle(300)
            assertEquals(expected, clock.settings.value!!.autoBrightness)
        }
        rule.onNodeWithText("Fixe : ne suit plus la lumière de la pièce.").assertExists()
        picture("2b-luminosite-fixe")
    }

    @Test
    fun timerFromTheWheelsToTheEnd() {
        home(Tab.Timer)
        picture("12-minuteur")
        rule.onNodeWithText("3 min").performClick()
        settle(2000)
        rule.onNodeWithContentDescription("Secondes").performTouchInput { swipeUp(centerY, centerY - 20f, 400) }
        settle(2000)
        rule.onNodeWithText("Lancer").performClick()
        settle(4_000)
        val started = clock.timer.value!!
        assertEquals(Countdown.State.Running, started.state)
        assert(started.duration in 180..239 && started.duration % 5 == 0) { started.duration }
        picture("13-minuteur-en-cours")
        rule.onNodeWithText("Pause").performClick()
        settle()
        assertEquals(Countdown.State.Paused, clock.timer.value!!.state)
        rule.onNodeWithText("1 min").performClick()
        settle()
        assertEquals(started.duration + 60, clock.timer.value!!.duration)
        rule.onNodeWithText("Reprendre").performClick()
        settle()
        clock.timer.value = Countdown(Countdown.State.Paused, started.duration, pausedMs = 9_000)
        settle()
        picture("13b-moins-d-une-minute")
        rule.onNodeWithText("9").assertExists()
        clock.timer.value = Countdown(Countdown.State.Done, started.duration, SystemClock.elapsedRealtime())
        settle()
        picture("14-minuteur-termine")
        rule.onNodeWithText("Arrêter").performClick()
        settle()
        assertEquals(Countdown(), clock.timer.value)
        rule.onNodeWithText("Lancer").assertExists()
    }

    @Test
    fun wheelsGoWhereTheyAreTold() {
        home(Tab.Timer)
        for ((name, seconds) in listOf("1 h 30" to 5400, "45 min" to 2700, "1 min" to 60, "1 h" to 3600, "5 min" to 300)) {
            rule.onNodeWithText(name).performSemanticsAction(SemanticsActions.OnClick)  // even when it is out of sight
            settle(3000)
            rule.onNodeWithText("Lancer").performClick()
            settle(800)
            assertEquals(seconds, clock.timer.value!!.duration)
            rule.onNodeWithText("Arrêter").performClick()
            settle(800)
        }
    }

    @Test
    fun clockThatNeedsAnUpdate() {
        clock.timer.value = null
        val old = object : Clock by clock {
            override suspend fun run() = Unit
        }
        show { HomeContent(old, demo = false, Tab.Timer, {}, {}, { _, _ -> }) {} }
        picture("15-mise-a-jour-necessaire")
        rule.onNodeWithText("Lancer").assertDoesNotExist()
    }

    @Test
    fun offline() {
        clock.link.value = Link.Offline
        home()
        picture("6-hors-ligne")
    }

    @Test
    fun welcome() {
        connect(ConnectStep.Welcome)
        picture("7-bienvenue")
    }

    @Test
    fun search() {
        connect(ConnectStep.Search(listOf(FoundClock("192.168.1.22", "", "2.1.0"))))
        picture("8-recherche")
    }

    @Test
    fun code() {
        connect(ConnectStep.Code("192.168.1.22"))
        rule.onNodeWithContentDescription("Code affiché par l'horloge").performTextInput("041")
        settle()
        picture("9-code")
    }

    @Test
    fun calibration() {
        show { CalibrationContent(listOf(6, 5, 4, 3), {}, {}) }
        picture("10-calibration")
    }

    @Test
    @Config(qualifiers = "fr-w998dp-h448dp-land-xhdpi")
    fun landscape() {
        clock.edit { it.copy(scene = BuiltInScenes.all[4], boxLight = BoxLight(colors = listOf(Rgb(0xffa552)))) }
        home()
        picture("11-paysage")
    }
}

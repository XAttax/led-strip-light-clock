package io.github.xattax.ledclock.data

import android.os.SystemClock
import io.github.xattax.ledclock.model.BuiltInScenes
import io.github.xattax.ledclock.model.ClockState
import io.github.xattax.ledclock.model.Countdown
import io.github.xattax.ledclock.model.Geometry
import io.github.xattax.ledclock.model.Look
import io.github.xattax.ledclock.model.Scene
import io.github.xattax.ledclock.model.SceneAnimation
import io.github.xattax.ledclock.model.Scenes
import io.github.xattax.ledclock.model.Settings
import io.github.xattax.ledclock.model.TurningDigits
import io.github.xattax.ledclock.model.timerFigures
import java.time.LocalTime
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.pow
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.update

/** A clock that only exists in the phone, to try the app without the real one. */
class DemoClock(
    private val elapsed: () -> Long = SystemClock::elapsedRealtime,
    private val now: () -> LocalTime = LocalTime::now,
) : Clock {
    override val link = MutableStateFlow(Link.Online)
    override val settings = MutableStateFlow<Settings?>(Settings(scene = BuiltInScenes.all.first()))
    override val look = MutableStateFlow<Look?>(null)
    override val boxesMapped = MutableStateFlow(true)
    override val timer = MutableStateFlow<Countdown?>(Countdown())

    private val saved = MutableStateFlow(emptyList<Scene>())
    private var solo = -1

    override suspend fun run() {
        var shown: Settings? = null
        var animation = SceneAnimation(settings.value!!.scene, settings.value!!.boxLight)
        val digits = TurningDigits()
        while (true) {
            val wanted = settings.value!!
            if (shown?.scene != wanted.scene || shown.boxLight != wanted.boxLight) {
                animation = SceneAnimation(wanted.scene, wanted.boxLight)
            }
            shown = wanted
            look.value = Look().also { frame ->
                animation.advance(0.066f)
                val ms = elapsed()
                val counting = countdown(ms)
                val figures = counting?.let { timerFigures(it.leftSeconds(ms)) }
                digits.show(figures ?: Geometry.figuresOf(now().run { hour * 60 + minute }), wanted.transition, ms, counting != null)
                animation.draw(digits, frame)
                frame.digitLevel = beat(counting, ms) * if (wanted.on || counting != null) (wanted.brightness / 100f).coerceAtLeast(.05f).pow(.6f) else 0f
                frame.boxLevel = if (wanted.on) (wanted.boxBrightness / 100f).pow(.8f) else 0f
                frame.soloLed = solo
            }
            delay(66)
        }
    }

    /** The countdown that takes the place of the time, if there is one. */
    private fun countdown(ms: Long): Countdown? {
        val current = timer.value!!
        if (current.state == Countdown.State.Running && ms >= current.endsAt) {
            timer.value = current.copy(state = Countdown.State.Done)
        } else if (current.state == Countdown.State.Done && ms >= current.endsAt + 60_000) {
            timer.value = Countdown()
        }
        return timer.value!!.takeIf { it.state != Countdown.State.Idle }
    }

    /** Like the real one, breathes while paused and calls once it is over. */
    private fun beat(countdown: Countdown?, ms: Long): Float {
        val (depth, period) = when (countdown?.state) {
            Countdown.State.Paused -> .5f to 2600L
            Countdown.State.Done -> .8f to 1000L
            else -> return 1f
        }
        return 1 - depth * (.5f - .5f * cos(ms % period * 2 * PI.toFloat() / period))
    }

    override suspend fun startTimer(seconds: Int) {
        timer.value = Countdown(Countdown.State.Running, seconds, elapsed() + seconds * 1000L)
    }

    override suspend fun pauseTimer(paused: Boolean) = timer.update {
        val current = it!!
        val left = current.leftMs(elapsed())
        if (paused) current.copy(state = Countdown.State.Paused, pausedMs = left)
        else current.copy(state = Countdown.State.Running, endsAt = elapsed() + left, pausedMs = 0)
    }

    override suspend fun extendTimer(seconds: Int) {
        val current = timer.value!!
        when (current.state) {
            Countdown.State.Running -> timer.value = current.copy(duration = current.duration + seconds, endsAt = current.endsAt + seconds * 1000L)
            Countdown.State.Paused -> timer.value = current.copy(duration = current.duration + seconds, pausedMs = current.pausedMs + seconds * 1000L)
            else -> startTimer(seconds)
        }
    }

    override suspend fun stopTimer() {
        timer.value = Countdown()
    }

    override fun edit(change: (Settings) -> Settings) = settings.update { change(it!!) }

    override suspend fun state() = ClockState(version = "démo", settings = settings.value!!, boxesMapped = true, paired = true)

    override suspend fun scenes() = Scenes(BuiltInScenes.all, saved.value)

    override suspend fun save(scene: Scene) = saved.update { old -> old.filter { it.id != scene.id } + scene }

    override suspend fun delete(sceneId: String) = saved.update { old -> old.filter { it.id != sceneId } }

    override suspend fun lightBox(led: Int) {
        solo = led
    }

    override suspend fun saveBoxOrder(order: List<Int>) {
        solo = -1
    }

    override suspend fun unpair() = Unit
}

package io.github.xattax.ledclock.model

import kotlin.math.abs
import kotlinx.serialization.Serializable

/** The countdown as the clock describes it, at the instant it does. */
@Serializable
data class CountdownReport(val state: String = "idle", val duration: Int = 0, val left: Double = 0.0) {
    fun at(now: Long) = Countdown(
        state = when (state) {
            "running" -> Countdown.State.Running
            "paused" -> Countdown.State.Paused
            "done" -> Countdown.State.Done
            else -> Countdown.State.Idle
        },
        duration = duration,
        endsAt = if (state == "running") now + (left * 1000).toLong() else 0,
        pausedMs = if (state == "paused") (left * 1000).toLong() else 0,
    )
}

/** A countdown that goes on by itself in the phone. Times are in milliseconds of `SystemClock.elapsedRealtime`. */
data class Countdown(
    val state: State = State.Idle,
    /** In seconds, extra minutes included. */
    val duration: Int = 0,
    val endsAt: Long = 0,
    val pausedMs: Long = 0,
) {
    enum class State { Idle, Running, Paused, Done }

    fun leftMs(now: Long) = when (state) {
        State.Running -> (endsAt - now).coerceAtLeast(0)
        State.Paused -> pausedMs
        else -> 0
    }

    /** Seconds as the clock shows them: the last one lasts until the very end. */
    fun leftSeconds(now: Long) = ((leftMs(now) + 999) / 1000).toInt()

    /** The same countdown, apart from the time that the message took to arrive. */
    fun sameAs(other: Countdown) = state == other.state && duration == other.duration && pausedMs == other.pausedMs &&
        abs(endsAt - other.endsAt) < 400

    companion object {
        const val MOST_SECONDS = 24 * 3600 - 1
    }
}

/** 45, 5:00, 1:02:30: as short as can be, for the big figures. */
fun timerNumber(seconds: Int): String {
    val minutes = seconds / 60 % 60
    return when {
        seconds < 60 -> "$seconds"
        seconds < 3600 -> "%d:%02d".format(minutes, seconds % 60)
        else -> "%d:%02d:%02d".format(seconds / 3600, minutes, seconds % 60)
    }
}

/** The same in a sentence: 45 s, 5:00, 1:02:30. */
fun timerText(seconds: Int) = timerNumber(seconds) + if (seconds < 60) " s" else ""

/**
 * What the four digits show, -1 for none: minutes and seconds, or hours and minutes from 100 minutes on. No leading zeros,
 * except at the end.
 */
fun timerFigures(seconds: Int): IntArray {
    val pairs = if (seconds < 100 * 60) seconds else (seconds + 59) / 60
    val figures = intArrayOf(pairs / 600, pairs / 60 % 10, pairs % 60 / 10, pairs % 10)
    val first = figures.indexOfFirst { it > 0 }
    for (i in 0 until first) figures[i] = -1
    return figures
}

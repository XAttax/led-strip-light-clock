package io.github.xattax.ledclock.data

import io.github.xattax.ledclock.model.ClockState
import io.github.xattax.ledclock.model.Countdown
import io.github.xattax.ledclock.model.Look
import io.github.xattax.ledclock.model.Scene
import io.github.xattax.ledclock.model.Scenes
import io.github.xattax.ledclock.model.Settings
import java.io.IOException
import kotlinx.coroutines.flow.StateFlow

enum class Link { Connecting, Online, Offline, Unpaired }

/** What the clock answers when it refuses something. */
class Refusal(val status: Int, message: String) : IOException(message)

/** A clock on the wall, or a simulated one. */
interface Clock {
    val link: StateFlow<Link>
    val settings: StateFlow<Settings?>
    val look: StateFlow<Look?>
    val boxesMapped: StateFlow<Boolean>

    /** The light around the clock: "night", "dark", "lit" or "bright". null when its firmware is too old (before 2.3). */
    val room: StateFlow<String?>

    /** null when the clock has not said anything yet, or when its firmware is too old (before 2.2). */
    val timer: StateFlow<Countdown?>

    /** Stays connected for as long as it is not cancelled. */
    suspend fun run()

    /** Applies at once in the app, and on the clock an instant later. */
    fun edit(change: (Settings) -> Settings)

    suspend fun state(): ClockState
    suspend fun scenes(): Scenes
    suspend fun save(scene: Scene)
    suspend fun delete(sceneId: String)

    /** Lights a single LED of the boxes, or stops with -1. */
    suspend fun lightBox(led: Int)

    /** For each LED along the wire, the box that it lights. */
    suspend fun saveBoxOrder(order: List<Int>)
    suspend fun unpair()

    suspend fun startTimer(seconds: Int)
    suspend fun pauseTimer(paused: Boolean)
    suspend fun extendTimer(seconds: Int)
    suspend fun stopTimer()
}

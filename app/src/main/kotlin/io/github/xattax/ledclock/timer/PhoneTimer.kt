package io.github.xattax.ledclock.timer

import android.app.AlarmManager
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.graphics.drawable.Icon
import android.media.AudioAttributes
import android.os.Build
import android.os.SystemClock
import android.provider.Settings
import io.github.xattax.ledclock.MainActivity
import io.github.xattax.ledclock.R
import io.github.xattax.ledclock.model.Countdown
import io.github.xattax.ledclock.model.timerText
import java.time.LocalTime
import java.time.format.DateTimeFormatter

/**
 * The part of a countdown that belongs to the phone: a notification that counts down with the clock, and an alarm that
 * rings at the end, even if the app is closed or the clock unplugged. The clock has no loudspeaker.
 */
class PhoneTimer(private val context: Context) {
    private val alarms = context.getSystemService(AlarmManager::class.java)
    private val notifications = context.getSystemService(NotificationManager::class.java)

    /** To be called whenever the countdown of the clock changes. */
    fun follow(countdown: Countdown) {
        when (countdown.state) {
            Countdown.State.Running -> {
                silence()
                notifications.cancel(OVER)
                wakeAt(countdown.endsAt, TimerReceiver.RING)
                show(countdown)
            }
            Countdown.State.Paused -> {
                silence()
                alarms.cancel(broadcast(TimerReceiver.RING))
                show(countdown)
            }
            Countdown.State.Idle -> {
                silence()
                alarms.cancel(broadcast(TimerReceiver.RING))
                notifications.cancel(ONGOING)
            }
            Countdown.State.Done -> Unit  // the alarm takes care of it
        }
    }

    fun ring() {
        createChannels()
        notifications.cancel(ONGOING)
        val ringing = builder(RINGS)
            .setContentTitle("C'est l'heure !")
            .setContentText("Le minuteur est terminé.")
            .setCategory(Notification.CATEGORY_ALARM)
            .addAction(action("Arrêter", TimerReceiver.STOP))
            .addAction(action("+1 min", TimerReceiver.EXTEND))
            .setDeleteIntent(broadcast(TimerReceiver.STOP))
            .build()
        ringing.flags = ringing.flags or Notification.FLAG_INSISTENT  // repeats the sound until it is answered
        notifications.notify(RINGING, ringing)
        wakeAt(SystemClock.elapsedRealtime() + RING_MS, TimerReceiver.HUSH)
    }

    /** Nobody has answered: stops ringing, but leaves a trace. */
    fun giveUp() {
        val ended = LocalTime.now().minusSeconds(RING_MS / 1000)
        silence()
        notifications.notify(
            OVER,
            builder(COUNTS).setContentTitle("Minuteur terminé").setContentText("Il a sonné à ${hour(ended)}.").setAutoCancel(true).build(),
        )
    }

    fun silence() {
        alarms.cancel(broadcast(TimerReceiver.HUSH))
        notifications.cancel(RINGING)
    }

    private fun show(countdown: Countdown) {
        createChannels()
        val left = countdown.leftMs(SystemClock.elapsedRealtime())
        val builder = builder(COUNTS)
            .setCategory(Notification.CATEGORY_STOPWATCH)
            .setOngoing(true)
            .setOnlyAlertOnce(true)
        if (countdown.state == Countdown.State.Running) {
            builder
                .setContentTitle("Minuteur")
                .setContentText("Fin à ${hour(LocalTime.now().plusNanos(left * 1_000_000))}")
                .setWhen(System.currentTimeMillis() + left)
                .setShowWhen(true)
                .setUsesChronometer(true)
                .setChronometerCountDown(true)
                .addAction(action("Pause", TimerReceiver.PAUSE))
        } else {
            builder
                .setContentTitle("Minuteur en pause")
                .setContentText("Il reste ${timerText(((left + 999) / 1000).toInt())}")
                .addAction(action("Reprendre", TimerReceiver.RESUME))
        }
        builder.addAction(action("+1 min", TimerReceiver.EXTEND)).addAction(action("Arrêter", TimerReceiver.STOP))
        // Stays in view in the status bar, next to the time.
        if (Build.VERSION.SDK_INT >= 37) builder.setRequestPromotedOngoing(true)
        notifications.notify(ONGOING, builder.build())
    }

    private fun builder(channel: String) = Notification.Builder(context, channel)
        .setSmallIcon(R.drawable.ic_clock)
        .setColor(0xFFE3AE75.toInt())
        .setVisibility(Notification.VISIBILITY_PUBLIC)
        .setContentIntent(
            PendingIntent.getActivity(
                context, 0, Intent(context, MainActivity::class.java).setAction(MainActivity.SHOW_TIMER), PendingIntent.FLAG_IMMUTABLE,
            ),
        )

    private fun createChannels() {
        val counts = NotificationChannel(COUNTS, "Minuteur en cours", NotificationManager.IMPORTANCE_DEFAULT)
        counts.setSound(null, null)
        counts.enableVibration(false)
        val rings = NotificationChannel(RINGS, "Sonnerie du minuteur", NotificationManager.IMPORTANCE_HIGH)
        rings.setSound(
            Settings.System.DEFAULT_ALARM_ALERT_URI,
            AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_ALARM).setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build(),
        )
        rings.vibrationPattern = longArrayOf(0, 500, 300, 500, 900)
        notifications.createNotificationChannels(listOf(counts, rings))
    }

    private fun wakeAt(elapsed: Long, action: String) =
        alarms.setExactAndAllowWhileIdle(AlarmManager.ELAPSED_REALTIME_WAKEUP, elapsed, broadcast(action))

    private fun broadcast(action: String) = PendingIntent.getBroadcast(
        context, 0, Intent(context, TimerReceiver::class.java).setAction(action),
        PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
    )

    private fun action(title: String, action: String) =
        Notification.Action.Builder(null as Icon?, title, broadcast(action)).build()

    companion object {
        const val RING_MS = 58_000L  // the clock calls for one minute
        const val COUNTS = "timer"
        const val RINGS = "ring"
        const val ONGOING = 1
        const val RINGING = 2
        const val OVER = 3

        fun hour(time: LocalTime): String = time.format(DateTimeFormatter.ofPattern("H:mm"))
    }
}

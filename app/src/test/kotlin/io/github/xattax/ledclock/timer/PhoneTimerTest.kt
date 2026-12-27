package io.github.xattax.ledclock.timer

import android.app.AlarmManager
import android.app.Application
import android.app.Notification
import android.app.NotificationManager
import android.content.Intent
import android.os.Looper
import android.os.SystemClock
import io.github.xattax.ledclock.data.Pairing
import io.github.xattax.ledclock.data.Store
import io.github.xattax.ledclock.model.Countdown
import java.util.concurrent.TimeUnit
import kotlinx.coroutines.runBlocking
import mockwebserver3.MockResponse
import mockwebserver3.MockWebServer
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.shadows.ShadowAlarmManager

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [36])
class PhoneTimerTest {
    private val app: Application = RuntimeEnvironment.getApplication()
    private val timer = PhoneTimer(app)
    private val notifications = shadowOf(app.getSystemService(NotificationManager::class.java))
    private val alarms = shadowOf(app.getSystemService(AlarmManager::class.java))

    init {
        ShadowAlarmManager.setAutoSchedule(true)
    }

    private val now get() = SystemClock.elapsedRealtime()

    private fun running(seconds: Int) = Countdown(Countdown.State.Running, seconds, now + seconds * 1000L)
    private fun title(id: Int) = notifications.getNotification(id)?.extras?.getString(Notification.EXTRA_TITLE)

    /** Lets the time go by, delivering the alarms like Android does. */
    private fun pass(seconds: Long) = shadowOf(Looper.getMainLooper()).idleFor(seconds, TimeUnit.SECONDS)

    @Test
    fun `the phone counts down and rings on time`() {
        timer.follow(running(90))
        val shown = notifications.getNotification(PhoneTimer.ONGOING)
        assertTrue(shown.extras.getBoolean(Notification.EXTRA_SHOW_CHRONOMETER) && shown.extras.getBoolean(Notification.EXTRA_CHRONOMETER_COUNT_DOWN))
        assertEquals(System.currentTimeMillis() + 90_000.0, shown.`when`.toDouble(), 2_000.0)
        assertEquals(listOf("Pause", "+1 min", "Arrêter"), shown.actions.map { it.title })
        assertEquals(now + 90_000, alarms.peekNextScheduledAlarm()!!.triggerAtMs)
        pass(89)
        assertNull(title(PhoneTimer.RINGING))
        pass(2)
        assertEquals("C'est l'heure !", title(PhoneTimer.RINGING))
        assertNull(title(PhoneTimer.ONGOING))
        val ringing = notifications.getNotification(PhoneTimer.RINGING)
        assertNotEquals(0, ringing.flags and Notification.FLAG_INSISTENT)
        assertNotNull(app.getSystemService(NotificationManager::class.java).getNotificationChannel(ringing.channelId).sound)
        timer.follow(Countdown(Countdown.State.Done, 90))  // the clock says so too: nothing changes
        assertEquals("C'est l'heure !", title(PhoneTimer.RINGING))
        pass(60)  // nobody answers
        assertNull(title(PhoneTimer.RINGING))
        assertEquals("Minuteur terminé", title(PhoneTimer.OVER))
        assertNull(alarms.peekNextScheduledAlarm())
    }

    @Test
    fun `a pause and a stop cancel the alarm`() {
        timer.follow(running(90))
        timer.follow(Countdown(Countdown.State.Paused, 90, pausedMs = 61_200))
        assertNull(alarms.peekNextScheduledAlarm())
        assertEquals("Minuteur en pause", title(PhoneTimer.ONGOING))
        assertEquals("Il reste 1:02", notifications.getNotification(PhoneTimer.ONGOING).extras.getString(Notification.EXTRA_TEXT))
        timer.follow(running(30))
        timer.follow(running(60))  // extended: only one alarm
        assertEquals(1, alarms.scheduledAlarms.size)
        timer.follow(Countdown())
        assertNull(alarms.peekNextScheduledAlarm())
        assertEquals(0, notifications.size())
    }

    @Test
    fun `the buttons of the notification reach the clock`() {
        MockWebServer().use { server ->
            server.start()
            runBlocking { Store(app).save(Pairing("127.0.0.1:${server.port}", "", "secret")) }
            fun press(action: String, answer: String): String {
                server.enqueue(MockResponse(body = answer))
                TimerReceiver().onReceive(app, Intent(app, TimerReceiver::class.java).setAction(action))
                var request = server.takeRequest(100, TimeUnit.MILLISECONDS)
                repeat(50) {
                    shadowOf(Looper.getMainLooper()).idle()
                    if (request == null) request = server.takeRequest(50, TimeUnit.MILLISECONDS) else Thread.sleep(10)
                }
                val sent = request!!
                assertEquals("Bearer secret", sent.headers["Authorization"])
                return "${sent.method} ${sent.url.encodedPath} ${sent.body?.utf8().orEmpty()}".trim()
            }
            timer.follow(running(90))
            assertEquals("PATCH /api/v1/timer {\"paused\":true}", press(TimerReceiver.PAUSE, """{"state":"paused","duration":90,"left":80}"""))
            assertEquals("Minuteur en pause", title(PhoneTimer.ONGOING))
            assertEquals("PATCH /api/v1/timer {\"paused\":false}", press(TimerReceiver.RESUME, """{"state":"running","duration":90,"left":80}"""))
            assertEquals("Minuteur", title(PhoneTimer.ONGOING))
            timer.ring()
            assertEquals("PATCH /api/v1/timer {\"add\":60}", press(TimerReceiver.EXTEND, """{"state":"running","duration":60,"left":60}"""))
            assertNull(title(PhoneTimer.RINGING))
            timer.ring()
            assertEquals("DELETE /api/v1/timer", press(TimerReceiver.STOP, """{"state":"idle","duration":0,"left":0}"""))
            assertEquals(0, notifications.size())
            assertNull(alarms.peekNextScheduledAlarm())
        }
    }
}

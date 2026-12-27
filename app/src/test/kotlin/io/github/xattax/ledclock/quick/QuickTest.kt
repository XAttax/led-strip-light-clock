package io.github.xattax.ledclock.quick

import android.app.Application
import android.appwidget.AppWidgetHostView
import android.graphics.Bitmap
import android.graphics.Canvas
import android.os.Looper
import android.view.View
import android.view.View.MeasureSpec
import android.widget.GridView
import android.widget.ImageView
import android.widget.RemoteViews
import android.widget.TextView
import io.github.xattax.ledclock.R
import io.github.xattax.ledclock.data.Known
import io.github.xattax.ledclock.data.Pairing
import io.github.xattax.ledclock.data.Store
import io.github.xattax.ledclock.model.BuiltInScenes
import io.github.xattax.ledclock.model.ProtocolJson
import io.github.xattax.ledclock.model.Scenes
import io.github.xattax.ledclock.model.Settings
import io.github.xattax.ledclock.quick.QuickControl.Companion.with
import java.io.File
import kotlinx.coroutines.runBlocking
import kotlinx.serialization.json.jsonObject
import mockwebserver3.MockResponse
import mockwebserver3.MockWebServer
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import org.robolectric.shadows.ShadowToast

@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [36], qualifiers = "fr-w448dp-h998dp-xhdpi")
class QuickTest {
    private val app: Application = RuntimeEnvironment.getApplication()
    private val store = Store(app)
    private val quick = QuickControl(app)
    private val server = MockWebServer()
    private val settings = Settings(brightness = 34, scene = BuiltInScenes.all[1])

    @Before
    fun pair() = runBlocking {
        server.start()
        store.save(Pairing("${server.hostName}:${server.port}", "", "token"))
        store.know { Known(settings, BuiltInScenes.all) }
    }

    @After
    fun forget() = runBlocking {
        store.forget()
        server.close()
    }

    private fun answer(settings: Settings) = server.enqueue(MockResponse(body = ProtocolJson.encodeToString(settings)))
    private fun sent() = server.takeRequest().let { it.method + " " + it.url.encodedPath to ProtocolJson.parseToJsonElement(it.body!!.utf8()).jsonObject }

    @Test
    fun `a tap goes to the clock, and what it answers is remembered`() = runBlocking {
        answer(settings.copy(on = false, brightness = 31))
        assertTrue(quick.change(QuickControl.power(false)))
        assertEquals("PATCH /api/v1/settings" to QuickControl.power(false), sent())
        assertEquals(31, quick.known()!!.settings.brightness)
        assertFalse(quick.known()!!.settings.on)
        assertEquals(BuiltInScenes.all, quick.known()!!.scenes)

        answer(settings.with(QuickControl.scene(BuiltInScenes.all[3])))
        assertTrue(quick.change(QuickControl.scene(BuiltInScenes.all[3])))
        val (_, patch) = sent()
        assertEquals(setOf("on", "scene"), patch.keys)
        assertEquals("aurora", quick.known()!!.settings.scene.id)
        assertTrue(quick.known()!!.settings.on)
    }

    @Test
    fun `a refusal or a silence is told, and nothing pretends to have changed`() = runBlocking {
        server.enqueue(MockResponse(code = 401, body = """{"error": "unknown phone"}"""))
        assertFalse(quick.change(QuickControl.power(false)))
        shadowOf(Looper.getMainLooper()).idle()
        assertEquals("L'horloge ne répond pas", ShadowToast.getTextOfLatestToast())
        assertTrue(quick.known()!!.settings.on)
        server.close()
        assertFalse(quick.change(QuickControl.brightness(5)))
        assertEquals(34, quick.known()!!.settings.brightness)
        assertFalse(quick.refresh())
        assertEquals(settings, quick.known()!!.settings)
    }

    @Test
    fun `scenes of the user come first`() = runBlocking {
        val mine = BuiltInScenes.all[2].copy(id = "a-1", name = "À moi")
        server.enqueue(MockResponse(body = """{"version": "2.4.0", "settings": ${ProtocolJson.encodeToString(settings)}}"""))
        server.enqueue(MockResponse(body = ProtocolJson.encodeToString(Scenes(BuiltInScenes.all, listOf(mine)))))
        assertTrue(quick.refresh())
        assertEquals(listOf("a-1", "classic"), quick.known()!!.scenes.take(2).map { it.id })
    }

    @Test
    fun `a clock that is forgotten leaves nothing behind`() = runBlocking {
        store.forget()
        quick.learn(settings)
        assertNull(quick.known())
        assertFalse(quick.change(QuickControl.power(false)))
    }

    /** Like the launcher does. Robolectric cannot choose between several sizes: that part is only checked on the phone. */
    private fun widget(views: RemoteViews, widthDp: Int, heightDp: Int): View {
        val host = AppWidgetHostView(app)
        host.addView(views.apply(app, host))
        val density = app.resources.displayMetrics.density
        repeat(3) {
            host.measure(
                MeasureSpec.makeMeasureSpec((widthDp * density).toInt(), MeasureSpec.EXACTLY),
                MeasureSpec.makeMeasureSpec((heightDp * density).toInt(), MeasureSpec.EXACTLY),
            )
            host.layout(0, 0, host.measuredWidth, host.measuredHeight)
            shadowOf(Looper.getMainLooper()).idle()
        }
        return host
    }

    private fun picture(view: View, name: String) {
        val bitmap = Bitmap.createBitmap(view.width, view.height, Bitmap.Config.ARGB_8888)
        view.draw(Canvas(bitmap))
        File("build/pictures").mkdirs()
        File("build/pictures/$name.png").outputStream().use { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }

    @Test
    fun `the widget shows the state and offers every scene`() {
        val on = widget(ClockWidget.controls(app, Known(settings, BuiltInScenes.all), true), 400, 210)
        picture(on, "16-widget")
        assertEquals("Éteindre l'horloge", on.findViewById<View>(R.id.power).contentDescription)
        val grid = on.findViewById<GridView>(R.id.scenes)
        assertEquals(BuiltInScenes.all.size, grid.adapter.count)
        assertEquals("Classique", grid.getChildAt(0).findViewById<TextView>(R.id.name).text)
        assertTrue(on.findViewById<ImageView>(R.id.bar0).colorFilter != on.findViewById<ImageView>(R.id.bar5).colorFilter)

        val off = widget(ClockWidget.controls(app, Known(settings.copy(on = false), BuiltInScenes.all), false), 400, 60)
        picture(off, "16b-widget-eteint")
        assertEquals("Allumer l'horloge", off.findViewById<View>(R.id.power).contentDescription)
        assertEquals(View.GONE, off.findViewById<View>(R.id.scenes).visibility)
        picture(widget(ClockWidget.views(app, false, null), 400, 110), "16c-widget-a-connecter")
    }
}

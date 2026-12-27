package io.github.xattax.ledclock.quick

import android.app.PendingIntent
import android.appwidget.AppWidgetManager
import android.content.BroadcastReceiver
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.util.SizeF
import android.util.TypedValue
import android.view.View
import android.widget.RemoteViews
import androidx.compose.ui.graphics.toArgb
import io.github.xattax.ledclock.MainActivity
import io.github.xattax.ledclock.R
import io.github.xattax.ledclock.data.Known
import io.github.xattax.ledclock.model.Geometry
import io.github.xattax.ledclock.model.Look
import io.github.xattax.ledclock.model.Rgb
import io.github.xattax.ledclock.model.Scene
import io.github.xattax.ledclock.model.SceneAnimation
import io.github.xattax.ledclock.model.TurningDigits
import io.github.xattax.ledclock.ui.Night
import io.github.xattax.ledclock.ui.asAccent
import kotlin.math.abs
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch

/** On the home screen: the power, six levels of light, and the scenes. */
class ClockWidget : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        val quick = QuickControl(context)
        val pending = goAsync()
        CoroutineScope(Dispatchers.Main).launch {
            try {
                when (intent.action) {
                    POWER -> quick.change(QuickControl.power(intent.getBooleanExtra(VALUE, true)))
                    BRIGHTNESS -> quick.change(QuickControl.brightness(intent.getIntExtra(VALUE, 50)))
                    SCENE -> {
                        val id = intent.getStringExtra(VALUE)
                        quick.known()?.scenes?.firstOrNull { it.id == id }?.let { quick.change(QuickControl.scene(it)) }
                    }
                    AppWidgetManager.ACTION_APPWIDGET_UPDATE -> {  // every half hour, and when it is added
                        quick.show()
                        quick.refresh()
                    }
                }
            } finally {
                pending.finish()
            }
        }
    }

    companion object {
        const val POWER = "io.github.xattax.ledclock.POWER"
        const val BRIGHTNESS = "io.github.xattax.ledclock.BRIGHTNESS"
        const val SCENE = "io.github.xattax.ledclock.SCENE"
        const val VALUE = "value"

        private val BARS = listOf(R.id.bar0, R.id.bar1, R.id.bar2, R.id.bar3, R.id.bar4, R.id.bar5)

        fun component(context: Context) = ComponentName(context, ClockWidget::class.java)

        fun draw(context: Context, paired: Boolean, known: Known?) {
            val manager = AppWidgetManager.getInstance(context) ?: return
            if (manager.getAppWidgetIds(component(context)).isEmpty()) return
            manager.updateAppWidget(component(context), views(context, paired, known))
        }

        fun views(context: Context, paired: Boolean, known: Known?): RemoteViews {
            if (!paired) {
                return RemoteViews(context.packageName, R.layout.widget_message).apply {
                    setOnClickPendingIntent(android.R.id.background, openApp(context))
                }
            }
            // One row of the home screen is only high enough for the controls.
            return RemoteViews(
                mapOf(SizeF(180f, 50f) to controls(context, known, false), SizeF(180f, 130f) to controls(context, known, true)),
            )
        }

        internal fun controls(context: Context, known: Known?, withScenes: Boolean) =
            RemoteViews(context.packageName, R.layout.widget).apply {
                val on = known?.settings?.on == true
                val accent = known?.settings?.digitColors()?.first()?.asAccent()
                    ?: known?.settings?.scene?.digits?.colors?.first()?.asAccent() ?: Night.oak
                setOnClickPendingIntent(android.R.id.background, openApp(context))

                tint(R.id.power_shape, if (on) accent.toArgb() else Night.raised.toArgb())
                tint(R.id.power_icon, if (on) Night.wall.toArgb() else Night.text.toArgb())
                setContentDescription(R.id.power, if (on) "Éteindre l'horloge" else "Allumer l'horloge")
                setOnClickPendingIntent(R.id.power, tap(context, Intent(POWER).putExtra(VALUE, !on), 0))

                val brightness = known?.settings?.brightness ?: 0
                val level = QuickControl.LEVELS.indices.minBy { abs(QuickControl.LEVELS[it] - brightness) }
                for ((i, bar) in BARS.withIndex()) {
                    val percent = QuickControl.LEVELS[i]
                    tint(bar, if (on && i <= level) accent.toArgb() else Night.line.toArgb())
                    setContentDescription(bar, "Luminosité $percent %")
                    setOnClickPendingIntent(bar, tap(context, Intent(BRIGHTNESS).putExtra(VALUE, percent), i + 1))
                }

                val scenes = known?.scenes.orEmpty()
                setViewVisibility(R.id.scenes, if (withScenes) View.VISIBLE else View.GONE)
                if (!withScenes) {
                    setViewLayoutMargin(R.id.controls, RemoteViews.MARGIN_BOTTOM, 0f, TypedValue.COMPLEX_UNIT_DIP)
                    val density = context.resources.displayMetrics.density
                    fun px(dp: Int) = (dp * density).toInt()
                    setViewPadding(android.R.id.background, px(14), px(4), px(14), px(4))
                    return@apply
                }
                val items = RemoteViews.RemoteCollectionItems.Builder().setHasStableIds(true).setViewTypeCount(1)
                for (scene in scenes) {
                    items.addItem(scene.id.hashCode().toLong(), tile(context, scene, on && scene.id == known?.settings?.scene?.id))
                }
                setRemoteAdapter(R.id.scenes, items.build())
                setPendingIntentTemplate(
                    R.id.scenes,
                    PendingIntent.getBroadcast(
                        context, 0, Intent(context, ClockWidget::class.java).setAction(SCENE),
                        PendingIntent.FLAG_MUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,  // each scene adds its id
                    ),
                )
            }

        private fun tile(context: Context, scene: Scene, chosen: Boolean) =
            RemoteViews(context.packageName, R.layout.widget_scene).apply {
                setImageViewBitmap(R.id.picture, picture(context, scene))
                setTextViewText(R.id.name, scene.name)
                setTextColor(R.id.name, (if (chosen) Night.text else Night.dim).toArgb())
                setInt(R.id.scene, "setBackgroundResource", if (chosen) R.drawable.widget_chosen else 0)
                setContentDescription(R.id.scene, "Ambiance ${scene.name}" + if (chosen) ", choisie" else "")
                setOnClickFillInIntent(R.id.scene, Intent().putExtra(VALUE, scene.id))
            }

        /** Every segment of the clock in the colours of the scene. It shows no time: it would soon be wrong. */
        private fun picture(context: Context, scene: Scene): Bitmap {
            val side = 11 * context.resources.displayMetrics.density
            val margin = side * .1f
            val bitmap = Bitmap.createBitmap(
                (Geometry.COLUMNS * side + 2 * margin).toInt(), (Geometry.ROWS * side + 2 * margin).toInt(), Bitmap.Config.ARGB_8888,
            )
            val look = Look()
            SceneAnimation(scene).draw(TurningDigits().apply { show(intArrayOf(8, 8, 8, 8), "none", 0) }, look)
            val canvas = Canvas(bitmap)
            val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply { strokeWidth = side * .17f }
            for (led in 0 until Geometry.DIGIT_LEDS) {
                val segment = Geometry.segments[led / Geometry.LEDS_PER_SEGMENT]
                fun place(along: Float, from: Float, to: Float) = margin + side * (from + (to - from) * (.1f + .8f * along))
                val start = led % Geometry.LEDS_PER_SEGMENT / Geometry.LEDS_PER_SEGMENT.toFloat()
                val end = start + 1.15f / Geometry.LEDS_PER_SEGMENT
                fun channel(c: Int) = (look.digits[led * 3 + c] * 255).toInt()
                paint.color = 0xff000000.toInt() or Rgb(channel(0), channel(1), channel(2)).value
                canvas.drawLine(
                    place(start, segment.fromX, segment.toX), place(start, segment.fromY, segment.toY),
                    place(end, segment.fromX, segment.toX), place(end, segment.fromY, segment.toY), paint,
                )
            }
            return bitmap
        }

        private fun RemoteViews.tint(view: Int, color: Int) = setInt(view, "setColorFilter", color)

        private fun tap(context: Context, intent: Intent, code: Int) = PendingIntent.getBroadcast(
            context, code, intent.setClass(context, ClockWidget::class.java),
            PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
        )

        private fun openApp(context: Context) =
            PendingIntent.getActivity(context, 1, Intent(context, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
    }
}

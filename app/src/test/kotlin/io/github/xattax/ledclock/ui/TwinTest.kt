package io.github.xattax.ledclock.ui

import android.graphics.Bitmap
import android.graphics.Canvas
import io.github.xattax.ledclock.model.BuiltInScenes
import io.github.xattax.ledclock.model.BoxLight
import io.github.xattax.ledclock.model.Look
import io.github.xattax.ledclock.model.Rgb
import io.github.xattax.ledclock.model.SceneAnimation
import java.io.File
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [36])
class TwinTest {
    @Test
    fun pictures() {
        val width = 1100
        val height = 480
        val out = Bitmap.createBitmap(width, height * 4, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(out)
        canvas.drawColor(0xff0f0c0a.toInt())
        val renderer = TwinRenderer().apply { wood = Wood.oak }
        val looks = listOf(
            SceneAnimation(BuiltInScenes.all[0], BoxLight()) to Pair(.8f, .8f),
            SceneAnimation(BuiltInScenes.all[1], BoxLight(colors = listOf(Rgb(0xffc98f)))) to Pair(.8f, .8f),
            SceneAnimation(BuiltInScenes.all[3], BoxLight(colors = listOf(Rgb(0xffffff)))) to Pair(.3f, .5f),
            SceneAnimation(BuiltInScenes.all[0], BoxLight()) to Pair(0f, 0f),
        )
        for ((i, entry) in looks.withIndex()) {
            val look = Look()
            entry.first.draw(if (i == 0) 11 * 60 + 36 else 14 * 60 + 52, look)
            look.digitLevel = entry.second.first
            look.boxLevel = entry.second.second
            renderer.update(look)
            canvas.save()
            canvas.translate(0f, i * height + 10f)
            canvas.clipRect(0, -10, width, height - 10)
            renderer.draw(canvas, width.toFloat())
            canvas.restore()
        }
        File("build/pictures").mkdirs()
        File("build/pictures/twin.png").outputStream().use { out.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }
}

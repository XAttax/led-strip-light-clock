package io.github.xattax.ledclock.ui

import android.graphics.Bitmap
import android.graphics.BlendMode
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LightingColorFilter
import android.graphics.Paint
import android.graphics.RectF
import io.github.xattax.ledclock.model.Geometry
import io.github.xattax.ledclock.model.Look
import io.github.xattax.ledclock.model.Painter
import kotlin.math.exp
import kotlin.math.hypot
import kotlin.math.pow

/**
 * Draws the clock as it hangs on the wall: an oak panel, and white cases whose edges are the segments.
 *
 * Light is computed, not painted: each LED adds its share to small maps (a dozen pixels per case) that the
 * GPU stretches over the wood, the walls of the cases and the room. Everything adds up in linear light.
 *
 * One unit is one case. The edges of the cases are in front, at (0, 0)-(7, 2); the wood is behind, seen
 * in perspective from `eyeX`, `eyeY`.
 */
class TwinRenderer {
    var wood: Wood? = null
    var eyeX = EYE_X
    var eyeY = EYE_Y

    private val segmentLight = FloatArray(Geometry.SEGMENTS * 3)
    private val ledLight = FloatArray(Geometry.DIGIT_LEDS * 3)
    private val boxLight = FloatArray(Geometry.BOXES * 3)
    private val woodMap = WoodMap()
    private val bloom = Glow(left = -1f, top = -1f, columns = 72, rows = 32, detail = 8f, spread = .15f)
    private val halo = Glow(left = -4f, top = -5f, columns = 45, rows = 36, detail = 3f, spread = 1.05f, fadeEdges = true)
    private val walls = Walls()
    private val edges = Edges()

    private val plain = Paint(Paint.FILTER_BITMAP_FLAG)
    private val room = Paint(Paint.FILTER_BITMAP_FLAG).apply { colorFilter = LightingColorFilter(Color.rgb(78, 73, 70), 0) }
    private val add = Paint(Paint.FILTER_BITMAP_FLAG).apply { blendMode = BlendMode.PLUS }
    private val multiply = Paint(Paint.FILTER_BITMAP_FLAG).apply { blendMode = BlendMode.MODULATE }
    private val mesh = Paint(Paint.ANTI_ALIAS_FLAG)
    private val spark = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
    private val area = RectF()

    fun update(look: Look) {
        val digitPower = power(look.digitLevel)
        val boxPower = power(look.boxLevel)
        for (segment in 0 until Geometry.SEGMENTS) {
            val first = segment * LEDS
            for (c in 0..2) {
                var sum = 0f
                for (i in 0 until LEDS) {
                    // The diffuser blends neighbours.
                    val here = Painter.linear(look.digits[(first + i) * 3 + c])
                    val before = Painter.linear(look.digits[(first + maxOf(i - 1, 0)) * 3 + c])
                    val after = Painter.linear(look.digits[(first + minOf(i + 1, LEDS - 1)) * 3 + c])
                    val light = (here * .5f + (before + after) * .25f) * digitPower
                    ledLight[(first + i) * 3 + c] = light
                    sum += light
                }
                segmentLight[segment * 3 + c] = sum / LEDS
            }
        }
        for (i in boxLight.indices) boxLight[i] = Painter.linear(look.boxes[i]) * boxPower
        woodMap.compute()
        bloom.compute(.2f)
        halo.compute(.42f)
    }

    /** `width`: of the whole view, in pixels. The glow on the wall goes beyond it. */
    fun draw(canvas: Canvas, width: Float, withHalo: Boolean = true) {
        canvas.save()
        val unit = width / WIDTH
        canvas.scale(unit, unit)
        canvas.translate(LEFT_MARGIN, TOP_MARGIN)
        if (withHalo) halo.draw(canvas, add)
        drawWood(canvas)
        walls.draw(canvas)
        drawSparks(canvas)
        edges.draw(canvas, 1 / unit)
        bloom.draw(canvas, add)
        canvas.restore()
    }

    private fun backX(x: Float) = eyeX + (x - eyeX) * DEPTH
    private fun backY(y: Float) = eyeY + (y - eyeY) * DEPTH

    private fun drawWood(canvas: Canvas) {
        area.set(backX(Wood.LEFT), backY(Wood.TOP), backX(Wood.RIGHT), backY(Wood.BOTTOM))
        val texture = wood
        if (texture == null) {
            spark.color = Color.rgb(52, 40, 30)
            canvas.drawRect(area, spark)
            return
        }
        canvas.drawBitmap(texture.unlit, null, area, room)
        canvas.saveLayer(area, add)
        canvas.drawBitmap(woodMap.bitmap, null, area, plain)
        canvas.drawBitmap(texture.lit, null, area, multiply)
        canvas.restore()
    }

    /** The LED of each case, under its top edge. */
    private fun drawSparks(canvas: Canvas) {
        for (box in 0 until Geometry.BOXES) {
            val x = box % Geometry.COLUMNS + .5f
            val y = (box / Geometry.COLUMNS).toFloat()
            val visible = ((backY(y) - y) / .08f).coerceIn(0f, 1f)
            val r = boxLight[box * 3]
            val g = boxLight[box * 3 + 1]
            val b = boxLight[box * 3 + 2]
            val strongest = maxOf(r, g, b)
            if (visible == 0f || strongest < .002f) continue
            val centerX = x + (backX(x) - x) * .7f
            val centerY = y + (backY(y) - y) * .7f + .03f
            spark.blendMode = BlendMode.PLUS
            spark.color = tone(r * 1.4f, g * 1.4f, b * 1.4f)
            spark.alpha = (190 * visible).toInt()
            area.set(centerX - .34f, centerY - .16f, centerX + .34f, centerY + .22f)
            canvas.drawBitmap(softDisc, null, area, spark)
            val white = strongest * .9f
            spark.color = tone(r * 3 + white, g * 3 + white, b * 3 + white)
            spark.alpha = (255 * visible).toInt()
            area.set(centerX - .075f, centerY - .032f * visible, centerX + .075f, centerY + .032f * visible)
            canvas.drawOval(area, spark)
            spark.blendMode = BlendMode.SRC_OVER
        }
    }

    private fun addScaled(from: FloatArray, index: Int, weight: Float, sum: FloatArray) {
        sum[0] += from[index * 3] * weight
        sum[1] += from[index * 3 + 1] * weight
        sum[2] += from[index * 3 + 2] * weight
    }

    /** What falls on the wood: inside a case its own LED and its four edges, outside the nearby edges. */
    private inner class WoodMap {
        private val detail = 12
        private val columns = ((Wood.RIGHT - Wood.LEFT) * detail).toInt()
        private val rows = ((Wood.BOTTOM - Wood.TOP) * detail).toInt()
        private val pixels = IntArray(columns * rows)
        private val sources = Array(columns * rows) { index ->
            val x = Wood.LEFT + (index % columns + .5f) * (Wood.RIGHT - Wood.LEFT) / columns
            val y = Wood.TOP + (index / columns + .5f) * (Wood.BOTTOM - Wood.TOP) / rows
            if (x > 0 && x < Geometry.COLUMNS && y > 0 && y < Geometry.ROWS) inside(x, y) else outside(x, y)
        }
        val bitmap: Bitmap = Bitmap.createBitmap(columns, rows, Bitmap.Config.ARGB_8888)
        private val sum = FloatArray(3)

        private inner class Sources(val box: Int, val boxWeight: Float, val segments: IntArray, val weights: FloatArray)

        private fun inside(x: Float, y: Float): Sources {
            val box = y.toInt() * Geometry.COLUMNS + x.toInt()
            val u = x - x.toInt()
            val v = y - y.toInt()
            val away = (u - .5f) * (u - .5f) + v * v
            val around = edgesOf(box)
            val distances = floatArrayOf(v, 1 - v, u, 1 - u)  // same order as edgesOf
            val kept = around.indices.filter { around[it] >= 0 }
            return Sources(
                box, .2f + .8f * .22f / (.22f + away),
                IntArray(kept.size) { around[kept[it]] },
                FloatArray(kept.size) { .07f + .3f * exp(-distances[kept[it]] / .16f) },
            )
        }

        private fun outside(x: Float, y: Float): Sources {
            val near = Geometry.segments.indices.map { it to distance(x, y, it) }.filter { it.second < 1f }
            return Sources(
                -1, 0f,
                IntArray(near.size) { near[it].first },
                FloatArray(near.size) { .3f * exp(-near[it].second / .26f) },
            )
        }

        private fun distance(x: Float, y: Float, segment: Int): Float = Geometry.segments[segment].run {
            val dx = maxOf(minOf(fromX, toX) - x, x - maxOf(fromX, toX), 0f)
            val dy = maxOf(minOf(fromY, toY) - y, y - maxOf(fromY, toY), 0f)
            hypot(dx, dy)
        }

        fun compute() {
            for (i in pixels.indices) {
                val source = sources[i]
                sum.fill(0f)
                if (source.box >= 0) addScaled(boxLight, source.box, source.boxWeight, sum)
                for (k in source.segments.indices) addScaled(segmentLight, source.segments[k], source.weights[k], sum)
                pixels[i] = tone(sum[0], sum[1], sum[2])
            }
            bitmap.setPixels(pixels, 0, columns, 0, 0, columns, rows)
        }
    }

    /** A blurred copy of the segments, for what the eye and the wall do with bright light. */
    private inner class Glow(
        private val left: Float,
        private val top: Float,
        private val columns: Int,
        private val rows: Int,
        private val detail: Float,
        spread: Float,
        private val fadeEdges: Boolean = false,
    ) {
        private val source = FloatArray(columns * rows * 3)
        private val half = FloatArray(columns * rows * 3)
        private val pixels = IntArray(columns * rows)
        private val bitmap = Bitmap.createBitmap(columns, rows, Bitmap.Config.ARGB_8888)
        private val radius = (spread * detail * 2.6f).toInt().coerceAtLeast(2)
        private val kernel = FloatArray(2 * radius + 1) { exp(-((it - radius) / (spread * detail)).pow(2) / 2) }
            .let { raw -> raw.sum().let { total -> FloatArray(raw.size) { raw[it] / total } } }
        private val where = IntArray(Geometry.DIGIT_LEDS) { led ->
            val column = ((Geometry.ledX[led] - left) * detail).toInt()
            val row = ((Geometry.ledY[led] - top) * detail).toInt()
            row * columns + column
        }
        private val place = RectF(left, top, left + columns / detail, top + rows / detail)

        fun compute(gain: Float) {
            source.fill(0f)
            // Each LED stands for 1/9 of a segment: the gain does not depend on the detail of the map.
            val weight = gain * detail * detail / LEDS * .5f
            for (led in where.indices) for (c in 0..2) source[where[led] * 3 + c] += ledLight[led * 3 + c] * weight
            blur(source, half, step = 3, count = columns, lines = rows, jump = columns * 3)
            blur(half, source, step = columns * 3, count = rows, lines = columns, jump = 3)
            for (i in pixels.indices) {
                val fade = if (fadeEdges) fade(i % columns, columns) * fade(i / columns, rows) else 1f
                pixels[i] = tone(source[i * 3] * fade, source[i * 3 + 1] * fade, source[i * 3 + 2] * fade)
            }
            bitmap.setPixels(pixels, 0, columns, 0, 0, columns, rows)
        }

        private fun fade(index: Int, count: Int): Float {
            val t = (minOf(index, count - 1 - index) / (count * .3f)).coerceIn(0f, 1f)
            return t * t * (3 - 2 * t)
        }

        private fun blur(from: FloatArray, to: FloatArray, step: Int, count: Int, lines: Int, jump: Int) {
            for (line in 0 until lines) for (i in 0 until count) for (c in 0..2) {
                var sum = 0f
                for (k in maxOf(-radius, -i)..minOf(radius, count - 1 - i)) {
                    sum += from[line * jump + (i + k) * step + c] * kernel[k + radius]
                }
                to[line * jump + i * step + c] = sum
            }
        }

        fun draw(canvas: Canvas, paint: Paint) = canvas.drawBitmap(bitmap, null, place, paint)
    }

    /** The four inner sides of each case, made of white plastic that lets some light through. */
    private inner class Walls {
        private val points = 5
        private val vertices = FloatArray(Geometry.BOXES * 4 * points * 2 * 2)
        private val colors = IntArray(vertices.size / 2)
        private val indices = meshIndices(Geometry.BOXES * 4, points, 2)
        private val sum = FloatArray(3)

        fun draw(canvas: Canvas) {
            var at = 0
            for (box in 0 until Geometry.BOXES) {
                val x = (box % Geometry.COLUMNS).toFloat()
                val y = (box / Geometry.COLUMNS).toFloat()
                val around = edgesOf(box)
                for (side in 0..3) for (i in 0 until points) {
                    val t = i / (points - 1f)
                    val px = if (side < 2) x + t else x + side - 2
                    val py = if (side < 2) y + side else y + t
                    // The near walls of the case hide the far ones: those are flattened.
                    val seen = when (side) {
                        0 -> backY(py) > py
                        1 -> backY(py) < py
                        2 -> backX(px) > px
                        else -> backX(px) < px
                    }
                    val lamp = when (side) {
                        0 -> .1f + .5f * exp(-((t - .5f) / .2f).pow(2))
                        1 -> .42f - .5f * (t - .5f) * (t - .5f)
                        else -> .7f / (1 + 2.6f * t * t)
                    }
                    for (depth in 0..1) {
                        vertices[at * 2] = if (depth == 0 || !seen) px else backX(px)
                        vertices[at * 2 + 1] = if (depth == 0 || !seen) py else backY(py)
                        val ambient = if (depth == 0) .034f else .018f
                        sum[0] = ambient
                        sum[1] = ambient * .93f
                        sum[2] = ambient * .88f
                        addScaled(boxLight, box, lamp * (if (depth == 0) .7f else 1f), sum)
                        for (k in 0..3) {
                            if (around[k] < 0) continue
                            val through = if (k == side) (if (depth == 0) .55f else .13f) else .07f
                            addScaled(segmentLight, around[k], through, sum)
                        }
                        colors[at] = tone(sum[0], sum[1], sum[2])
                        at++
                    }
                }
            }
            canvas.drawVertices(
                Canvas.VertexMode.TRIANGLES, vertices.size, vertices, 0, null, 0, colors, 0, indices, 0, indices.size, mesh,
            )
        }
    }

    /** The segments: long hexagons of frosted plastic, one colour per LED. */
    private inner class Edges {
        private val along = LEDS + 4
        private val across = 6
        private val bars = allEdges.size
        private val vertices = FloatArray(bars * along * across * 2)
        private val colors = IntArray(vertices.size / 2)
        private val indices = meshIndices(bars, along, across)

        fun draw(canvas: Canvas, pixel: Float) {
            var at = 0
            for ((bar, edge) in allEdges.withIndex()) {
                val shape = edge.shape
                val length = 1 - 2 * GAP
                for (i in 0 until along) {
                    // Two points for each cut end, the outermost being transparent to smooth the outline.
                    val led = (i - 2).coerceIn(0, LEDS - 1)
                    val t = when (i) {
                        0 -> -pixel
                        1 -> 0f
                        along - 2 -> length
                        along - 1 -> length + pixel
                        else -> CUT + (length - 2 * CUT) * (led / (LEDS - 1f))
                    } + GAP
                    val halfWidth = if (i < 2 || i > along - 3) HALF_WIDTH - CUT else HALF_WIDTH
                    val x = shape.fromX + (shape.toX - shape.fromX) * t
                    val y = shape.fromY + (shape.toY - shape.fromY) * t
                    for (j in 0 until across) {
                        val offset = when (j) {
                            0 -> -halfWidth - pixel
                            1 -> -halfWidth
                            2 -> -halfWidth * .4f
                            3 -> halfWidth * .4f
                            4 -> halfWidth
                            else -> halfWidth + pixel
                        }
                        vertices[at * 2] = if (shape.horizontal) x else x + offset
                        vertices[at * 2 + 1] = if (shape.horizontal) y + offset else y
                        val outline = i == 0 || i == along - 1 || j == 0 || j == across - 1
                        val color = color(edge.segment, led, core = j == 2 || j == 3, upper = j < 3)
                        colors[at] = if (outline) color and 0xffffff else color
                        at++
                    }
                }
                check(at == (bar + 1) * along * across)
            }
            canvas.drawVertices(
                Canvas.VertexMode.TRIANGLES, vertices.size, vertices, 0, null, 0, colors, 0, indices, 0, indices.size, mesh,
            )
        }

        private fun color(segment: Int, led: Int, core: Boolean, upper: Boolean): Int {
            val plastic = if (upper) .052f else .036f
            if (segment < 0) return tone(plastic, plastic * .95f, plastic * .92f)
            val index = (segment * LEDS + led) * 3
            val r = ledLight[index]
            val g = ledLight[index + 1]
            val b = ledLight[index + 2]
            val white = if (core) maxOf(r, g, b) * .1f else 0f
            val gain = if (core) 2f else 1f
            return tone(plastic + r * gain + white, plastic * .95f + g * gain + white, plastic * .92f + b * gain + white)
        }
    }

    /** Segments, plus the edges between two digits' boxes that hold no LED. */
    private class Edge(val shape: Geometry.Segment, val segment: Int)

    companion object {
        const val LEFT_MARGIN = .56f
        const val TOP_MARGIN = .62f
        const val WIDTH = Geometry.COLUMNS + 2 * LEFT_MARGIN
        const val HEIGHT = Geometry.ROWS + 2 * TOP_MARGIN
        const val EYE_X = 3.5f
        const val EYE_Y = 2.6f

        private const val DEPTH = .93f
        private const val LEDS = Geometry.LEDS_PER_SEGMENT
        private const val HALF_WIDTH = .068f
        private const val CUT = .045f
        private const val GAP = .012f

        /** Even a dim clock is easy to read when one looks at it. */
        private fun power(level: Float) = if (level <= 0f) 0f else (.4f + .6f * level).pow(2.2f)

        /** Linear light to a colour of the screen. Very bright light keeps its hue instead of turning white. */
        private fun tone(r: Float, g: Float, b: Float): Int {
            val strongest = maxOf(r, g, b, 1e-6f)
            val scale = (1 - exp(-strongest * 1.35f)) / strongest
            fun channel(v: Float) = (Painter.srgb(v * scale) * 255 + .5f).toInt()
            return (255 shl 24) or (channel(r) shl 16) or (channel(g) shl 8) or channel(b)
        }

        private fun find(x1: Float, y1: Float, x2: Float, y2: Float) = Geometry.segments.indexOfFirst {
            minOf(it.fromX, it.toX) == x1 && minOf(it.fromY, it.toY) == y1 && maxOf(it.fromX, it.toX) == x2 && maxOf(it.fromY, it.toY) == y2
        }

        /** The segments at the top, bottom, left and right of each box, -1 where there is no LED. */
        private val boxEdges = Array(Geometry.BOXES) { box ->
            val x = (box % Geometry.COLUMNS).toFloat()
            val y = (box / Geometry.COLUMNS).toFloat()
            intArrayOf(find(x, y, x + 1, y), find(x, y + 1, x + 1, y + 1), find(x, y, x, y + 1), find(x + 1, y, x + 1, y + 1))
        }

        private fun edgesOf(box: Int) = boxEdges[box]

        private val allEdges: List<Edge> = Geometry.segments.mapIndexed { i, shape -> Edge(shape, i) } +
            (0 until Geometry.COLUMNS).flatMap { column ->
                (0..Geometry.ROWS).filter { find(column.toFloat(), it.toFloat(), column + 1f, it.toFloat()) < 0 }
                    .map { Edge(Geometry.Segment(column.toFloat(), it.toFloat(), column + 1f, it.toFloat()), -1) }
            }

        /** Triangles for `count` grids of `along` x `across` points. */
        private fun meshIndices(count: Int, along: Int, across: Int): ShortArray {
            val out = ArrayList<Short>()
            for (grid in 0 until count) for (i in 0 until along - 1) for (j in 0 until across - 1) {
                val a = grid * along * across + i * across + j
                for (v in intArrayOf(a, a + 1, a + across, a + 1, a + across, a + across + 1)) out += v.toShort()
            }
            return out.toShortArray()
        }

        /** Tinted by the colour of the paint. */
        private val softDisc: Bitmap by lazy {
            val size = 64
            val pixels = IntArray(size * size) {
                val away = hypot(it % size - 31.5f, it / size - 31.5f) / 32
                val light = (1 - away).coerceIn(0f, 1f).pow(2.2f)
                (light * 255).toInt() shl 24
            }
            Bitmap.createBitmap(pixels, size, size, Bitmap.Config.ARGB_8888).extractAlpha()
        }
    }
}

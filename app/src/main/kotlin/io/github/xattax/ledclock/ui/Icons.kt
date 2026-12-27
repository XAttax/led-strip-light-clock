package io.github.xattax.ledclock.ui

import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.PathParser
import androidx.compose.ui.unit.dp

/** Line icons on a 24 x 24 grid. */
object Icons {
    val power = icon("M12 3v8 M7.2 6.2a7.5 7.5 0 1 0 9.6 0")
    val drop = icon("M12 3.5c3.6 4.2 5.8 7 5.8 10.2a5.8 5.8 0 0 1-11.6 0C6.2 10.5 8.4 7.7 12 3.5z")
    val waves = icon("M3 8c3-3 6-3 9 0s6 3 9 0 M3 13c3-3 6-3 9 0s6 3 9 0 M3 18c3-3 6-3 9 0s6 3 9 0")
    val sliders = icon("M4 7h9 M17 7h3 M15 5v4 M4 12h3 M11 12h9 M9 10v4 M4 17h7 M15 17h5 M13 15v4")
    val hourglass = icon("M6 3.5h12 M6 20.5h12 M7.5 3.5v3.7L12 12l4.5-4.8V3.5 M7.5 20.5v-3.7L12 12l4.5 4.8v3.7")
    val play = icon("M8 5.5l10.5 6.5L8 18.5z")
    val pause = icon("M8.5 5.5v13 M15.5 5.5v13")
    val plus = icon("M12 5v14 M5 12h14")
    val check = icon("M5 12.5l4.5 4.5L19 7.5")
    val back = icon("M14.5 5.5L8 12l6.5 6.5")
    val close = icon("M6 6l12 12 M18 6L6 18")
    val undo = icon("M8 5L4 9l4 4 M4 9h10a5 5 0 0 1 0 10h-4")
    val pencil = icon("M5 19l1-4L16.5 4.5l3 3L9 18z M14 7l3 3")
    val trash = icon("M5 7h14 M10 7V4.5h4V7 M7 7l1 12.5h8L17 7 M10.5 10.5v5.5 M13.5 10.5v5.5")
    val wifiOff = icon("M4 4l16 16 M5 10.5a11 11 0 0 1 4-2.3 M13 7.6a11 11 0 0 1 6 2.9 M8 14a6 6 0 0 1 3-1.7 M12 18.5v.01")

    private fun icon(path: String) = ImageVector.Builder(
        defaultWidth = 24.dp, defaultHeight = 24.dp, viewportWidth = 24f, viewportHeight = 24f,
    ).addPath(
        pathData = PathParser().parsePathString(path).toNodes(),
        stroke = SolidColor(Color.White),
        strokeLineWidth = 1.8f,
        strokeLineCap = StrokeCap.Square,
        strokeLineJoin = StrokeJoin.Miter,
    ).build()
}

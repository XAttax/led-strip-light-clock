package io.github.xattax.ledclock.ui

import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.material3.LocalContentColor
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import io.github.xattax.ledclock.R
import io.github.xattax.ledclock.model.Rgb

/** A living room at night: warm darks, so that the only bright thing is the light of the clock. */
object Night {
    val wall = Color(0xFF0F0C0A)
    val surface = Color(0xFF1B1613)
    val raised = Color(0xFF29211C)
    val line = Color(0xFF41362E)
    val text = Color(0xFFF5ECE2)
    val dim = Color(0xFFB9AA9B)
    val oak = Color(0xFFE3AE75)
    val alert = Color(0xFFFF8F70)
}

/** The clock is made of bars with cut ends: so are the controls. */
val SegmentShape = CutCornerShape(34)
val PanelShape = CutCornerShape(14.dp)

private val Titles = FontFamily(
    Font(R.font.chakra_petch_medium, FontWeight.Medium),
    Font(R.font.chakra_petch_semibold, FontWeight.SemiBold),
)

object Type {
    val headline = TextStyle(fontFamily = Titles, fontWeight = FontWeight.SemiBold, fontSize = 30.sp, lineHeight = 35.sp)
    val huge = TextStyle(fontFamily = Titles, fontWeight = FontWeight.SemiBold, fontSize = 88.sp, lineHeight = 92.sp, fontFeatureSettings = "tnum")
    val number = TextStyle(fontFamily = Titles, fontWeight = FontWeight.SemiBold, fontSize = 40.sp, lineHeight = 46.sp, fontFeatureSettings = "tnum")
    val title = TextStyle(fontFamily = Titles, fontWeight = FontWeight.SemiBold, fontSize = 20.sp, lineHeight = 26.sp)
    val label = TextStyle(fontFamily = Titles, fontWeight = FontWeight.Medium, fontSize = 15.sp, lineHeight = 20.sp)
    val body = TextStyle(fontSize = 15.sp, lineHeight = 22.sp)
    val small = TextStyle(fontSize = 13.sp, lineHeight = 18.sp)
}

fun Rgb.toColor() = Color(0xff000000.toInt() or value)

/** The same hue, light enough to be read on a dark background. */
fun Rgb.asAccent(): Color {
    val strongest = maxOf(r, g, b)
    if (strongest < 24) return Night.oak
    fun channel(v: Int) = v / strongest.toFloat() * .78f + .22f
    return Color(channel(r), channel(g), channel(b))
}

@Composable
fun ClockTheme(accent: Color = Night.oak, content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = darkColorScheme(
            primary = accent,
            onPrimary = Night.wall,
            secondary = Night.oak,
            background = Night.wall,
            onBackground = Night.text,
            surface = Night.wall,
            onSurface = Night.text,
            surfaceVariant = Night.raised,
            onSurfaceVariant = Night.dim,
            outline = Night.line,
            error = Night.alert,
        ),
        typography = Typography(bodyLarge = Type.body, bodyMedium = Type.body, bodySmall = Type.small, labelLarge = Type.label),
    ) { CompositionLocalProvider(LocalContentColor provides Night.text, content = content) }
}

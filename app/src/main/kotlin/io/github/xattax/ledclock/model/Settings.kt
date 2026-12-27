package io.github.xattax.ledclock.model

import kotlinx.serialization.KSerializer
import kotlinx.serialization.Serializable
import kotlinx.serialization.descriptors.PrimitiveKind
import kotlinx.serialization.descriptors.PrimitiveSerialDescriptor
import kotlinx.serialization.encoding.Decoder
import kotlinx.serialization.encoding.Encoder
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.encodeToJsonElement
import kotlinx.serialization.json.jsonObject

// The JSON contract with the clock, described in docs/protocol.md.

val ProtocolJson = Json {
    ignoreUnknownKeys = true
    encodeDefaults = true
}

/** An sRGB colour, "#rrggbb" in JSON. */
@JvmInline
@Serializable(with = RgbSerializer::class)
value class Rgb(val value: Int) {
    constructor(r: Int, g: Int, b: Int) : this(r.coerceIn(0, 255) shl 16 or (g.coerceIn(0, 255) shl 8) or b.coerceIn(0, 255))

    val r get() = value shr 16 and 255
    val g get() = value shr 8 and 255
    val b get() = value and 255

    override fun toString() = "#%06x".format(value)
}

object RgbSerializer : KSerializer<Rgb> {
    override val descriptor = PrimitiveSerialDescriptor("Rgb", PrimitiveKind.STRING)
    override fun serialize(encoder: Encoder, value: Rgb) = encoder.encodeString(value.toString())
    override fun deserialize(decoder: Decoder) = Rgb(decoder.decodeString().removePrefix("#").toInt(16))
}

@Serializable
data class Layer(
    val effect: String = PAINT,
    val colors: List<Rgb> = listOf(Rgb(0xffffff)),
    val speed: Int = 50,
    val angle: Int = 0,
) {
    companion object {
        const val PAINT = "paint"
        const val MAX_COLORS = 14
    }
}

@Serializable
data class Scene(
    val id: String = "",
    val name: String = "",
    val digits: Layer = Layer(),
    val boxes: Layer = Layer(),
    val colon: Rgb = Rgb(0xffd9b0),
)

@Serializable
data class Scenes(val builtIn: List<Scene> = emptyList(), val saved: List<Scene> = emptyList())

@Serializable
data class BoxLight(val followScene: Boolean = false, val colors: List<Rgb> = listOf(Rgb(0x00c2e4))) {
    /** One colour per box, however many the clock remembers. */
    val all get() = List(Geometry.BOXES) { colors[if (colors.size >= Geometry.BOXES) it else it * colors.size / Geometry.BOXES] }

    fun paint(boxes: Set<Int>, color: Rgb): BoxLight {
        val painted = all.mapIndexed { i, old -> if (boxes.isEmpty() || i in boxes) color else old }
        return BoxLight(false, if (painted.distinct().size == 1) painted.take(1) else painted)
    }
}

@Serializable
data class Night(val enabled: Boolean = true, val from: Int = 0, val to: Int = 480, val warm: Boolean = true)

@Serializable
data class Settings(
    val on: Boolean = true,
    val autoBrightness: Boolean = true,
    /** What the wall shows, in automatic mode too: it then changes by itself with the light of the room. */
    val brightness: Int = 50,
    val boxBrightness: Int = 100,
    val boxLight: BoxLight = BoxLight(),
    val colon: String = "off",
    val transition: String = "fade",
    val night: Night = Night(),
    val scene: Scene = Scene(),
) {
    /** What to send to the clock so that it goes from `old` to this. */
    fun changesSince(old: Settings): JsonObject {
        val before = ProtocolJson.encodeToJsonElement(old).jsonObject
        val after = ProtocolJson.encodeToJsonElement(this).jsonObject
        return JsonObject(after.filter { (key, value) -> before[key] != value })
    }

    /** The colours of the 4 digits, from left to right, when they are plain ones. */
    fun digitColors(): List<Rgb>? = scene.digits.takeIf { it.effect == Layer.PAINT }?.let { layer ->
        List(Geometry.DIGITS) { layer.colors[if (layer.colors.size >= Geometry.DIGITS) it else it * layer.colors.size / Geometry.DIGITS] }
    }

    /** Paints some digits (0 is the leftmost). `shown`: their current colours, when a scene is animating them. */
    fun paintDigits(digits: Set<Int>, color: Rgb, shown: List<Rgb>): Settings {
        val painted = (digitColors() ?: shown).mapIndexed { i, old -> if (i in digits) color else old }
        return copy(scene = scene.copy(id = "", name = "", digits = Layer(Layer.PAINT, painted)))
    }
}

@Serializable
data class LiveMessage(
    val settings: Settings? = null,
    val boxesMapped: Boolean = false,
    /** Absent before version 2.3 of the firmware. */
    val room: String? = null,
    /** Absent before version 2.2 of the firmware. */
    val timer: CountdownReport? = null,
    val error: String? = null,
)

@Serializable
data class ClockState(
    val version: String = "",
    val uptime: Long = 0,
    val time: String = "",
    val paired: Boolean = false,
    val settings: Settings = Settings(),
    val boxesMapped: Boolean = false,
    val timer: CountdownReport? = null,
    val light: Light = Light(),
    val wifi: Wifi = Wifi(),
    val memory: Memory = Memory(),
    val boot: Boot = Boot(),
) {
    @Serializable
    data class Light(
        val sensor: Int = 0,
        val brightness: Float = 0f,
        val room: String? = null,
        val amps: Float = 0f,
        val limited: Boolean = false,
    )

    @Serializable
    data class Wifi(val ip: String = "", val mac: String = "", val rssi: Int = 0)

    @Serializable
    data class Memory(val free: Int = 0)

    @Serializable
    data class Boot(val resetReason: String = "", val lastRollback: String? = null)
}

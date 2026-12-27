package io.github.xattax.ledclock.data

import io.github.xattax.ledclock.model.ClockState
import io.github.xattax.ledclock.model.CountdownReport
import io.github.xattax.ledclock.model.ProtocolJson
import java.util.concurrent.TimeUnit
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runInterruptible
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import okhttp3.MediaType.Companion.toMediaType
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.RequestBody.Companion.toRequestBody

/** The HTTP requests of docs/protocol.md. `address`: host, or host:port. */
class ClockApi(val address: String, private val token: String? = null) {

    suspend fun request(method: String, path: String, body: JsonElement? = null): String = runInterruptible(Dispatchers.IO) {
        val content = body?.toString() ?: if (method == "GET" || method == "DELETE") null else ""
        val request = Request.Builder()
            .url("http://$address/api/v1$path")
            .method(method, content?.toRequestBody("application/json".toMediaType()))
            .apply { token?.let { header("Authorization", "Bearer $it") } }
            .build()
        http.newCall(request).execute().use { response ->
            val text = response.body.string()
            if (!response.isSuccessful) {
                val reason = runCatching { ProtocolJson.parseToJsonElement(text).jsonObject["error"]!!.jsonPrimitive.content }
                throw Refusal(response.code, reason.getOrDefault(response.message))
            }
            text
        }
    }

    suspend fun state() = ProtocolJson.decodeFromString<ClockState>(request("GET", "/state"))

    /** The clock then shows a code. */
    suspend fun askCode() {
        request("POST", "/pair")
    }

    /** Returns the token of this phone. */
    suspend fun confirmCode(code: String, phone: String): String {
        val answer = request("POST", "/pair/confirm", buildJsonObject {
            put("code", JsonPrimitive(code))
            put("name", JsonPrimitive(phone))
        })
        return ProtocolJson.parseToJsonElement(answer).jsonObject["token"]!!.jsonPrimitive.content
    }

    suspend fun startTimer(seconds: Int) = timer("POST", "seconds", JsonPrimitive(seconds))
    suspend fun pauseTimer(paused: Boolean) = timer("PATCH", "paused", JsonPrimitive(paused))
    suspend fun extendTimer(seconds: Int) = timer("PATCH", "add", JsonPrimitive(seconds))
    suspend fun stopTimer() = ProtocolJson.decodeFromString<CountdownReport>(request("DELETE", "/timer"))

    private suspend fun timer(method: String, name: String, value: JsonPrimitive) =
        ProtocolJson.decodeFromString<CountdownReport>(request(method, "/timer", buildJsonObject { put(name, value) }))

    companion object {
        val http: OkHttpClient by lazy {
            OkHttpClient.Builder()
                .connectTimeout(4, TimeUnit.SECONDS)
                .readTimeout(8, TimeUnit.SECONDS)
                .pingInterval(10, TimeUnit.SECONDS)  // also notices that the clock was unplugged
                .build()
        }
    }
}

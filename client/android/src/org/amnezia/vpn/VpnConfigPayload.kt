package org.amnezia.vpn

import java.io.File

object VpnConfigPayload {
    const val fileName = "vpn-config.json"
    const val token = "file:vpn-config.json"

    // Binder stores Java strings as UTF-16 in a 1 MB buffer shared by every
    // in-flight transaction. Stay far under that for the Intent and Messenger copies.
    const val maxInlineChars = 48_000

    fun stageIfNeeded(directory: File, config: String): String {
        if (config.length <= maxInlineChars)
            return config

        directory.mkdirs()
        val target = File(directory, fileName)
        val temporary = File(directory, "$fileName.tmp")
        temporary.writeText(config, Charsets.UTF_8)
        if (target.exists())
            target.delete()
        if (!temporary.renameTo(target)) {
            target.writeText(config, Charsets.UTF_8)
            temporary.delete()
        }
        return token
    }

    fun resolve(directory: File, payload: String?): String {
        if (payload.isNullOrEmpty())
            return ""
        if (payload != token)
            return payload
        val file = File(directory, fileName)
        if (!file.isFile)
            return ""
        return file.readText(Charsets.UTF_8)
    }
}

fun Throwable.isBinderTransactionTooLarge(): Boolean {
    val seen = HashSet<Throwable>()
    var current: Throwable? = this
    while (current != null && seen.add(current)) {
        if (current.javaClass.name.endsWith("TransactionTooLargeException"))
            return true
        current = current.cause
    }
    return false
}

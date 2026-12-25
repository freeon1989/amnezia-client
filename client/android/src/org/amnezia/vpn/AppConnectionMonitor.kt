package org.amnezia.vpn

import android.content.Context
import android.content.pm.PackageManager
import android.net.ConnectivityManager
import android.os.Build
import android.os.Process
import android.system.OsConstants
import java.io.File
import java.net.InetAddress
import java.net.InetSocketAddress
import java.net.NetworkInterface
import org.json.JSONArray
import org.json.JSONObject

object AppConnectionMonitor {

    private const val MAX_SOCKETS = 250

    fun snapshot(context: Context): String {
        return try {
            build(context)
        } catch (_: Exception) {
            unsupported("android-limited")
        }
    }

    private fun build(context: Context): String {
        val tcpReadable = File("/proc/net/tcp").canRead() || File("/proc/net/tcp6").canRead()
        val udpReadable = File("/proc/net/udp").canRead() || File("/proc/net/udp6").canRead()
        if (!tcpReadable && !udpReadable) {
            return unsupported(if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) "android-limited" else "android-old")
        }

        val sockets = mutableListOf<ProcSocket>()
        sockets += readSockets("/proc/net/tcp", ipv6 = false, udp = false)
        sockets += readSockets("/proc/net/tcp6", ipv6 = true, udp = false)
        sockets += readSockets("/proc/net/udp", ipv6 = false, udp = true)
        sockets += readSockets("/proc/net/udp6", ipv6 = true, udp = true)

        val connectivity = context.getSystemService(Context.CONNECTIVITY_SERVICE) as? ConnectivityManager
        val tunnel = tunnelAddresses()
        val packages = context.packageManager
        val labels = HashMap<String, String>()
        val seen = HashSet<String>()
        val connections = JSONArray()
        var foreignOwner = false

        for (socket in sockets) {
            if (connections.length() >= MAX_SOCKETS)
                break
            val uid = resolveUid(connectivity, socket)
            if (uid < Process.FIRST_APPLICATION_UID || uid == Process.myUid())
                continue
            val packageName = packageForUid(packages, uid, context.packageName) ?: continue
            if (packageName == context.packageName)
                continue
            foreignOwner = true
            val destination = normalizeIp(socket.remote)
            val local = normalizeIp(socket.local)
            if (destination.isEmpty() || isIgnored(destination) || isIgnored(local))
                continue
            val viaTunnel = tunnel.contains(local)
            val key = "$packageName|$destination|$viaTunnel|${socket.udp}"
            if (!seen.add(key))
                continue
            val entry = JSONObject()
            entry.put("appId", packageName)
            entry.put("appName", labels.getOrPut(packageName) { appLabel(packages, packageName) })
            entry.put("destination", destination)
            entry.put("viaTunnel", viaTunnel)
            entry.put("proto", if (socket.udp) "udp" else "tcp")
            connections.put(entry)
        }

        val root = JSONObject()
        root.put("supported", true)
        root.put("platform", "android")
        if (!foreignOwner)
            root.put("limitation", if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) "android-limited" else "android-old")
        root.put("connections", connections)
        return root.toString()
    }

    private fun resolveUid(connectivity: ConnectivityManager?, socket: ProcSocket): Int {
        if (connectivity != null && Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            try {
                val proto = if (socket.udp) OsConstants.IPPROTO_UDP else OsConstants.IPPROTO_TCP
                val local = InetSocketAddress(socket.local, socket.localPort)
                val remote = InetSocketAddress(socket.remote, socket.remotePort)
                val owner = connectivity.getConnectionOwnerUid(proto, local, remote)
                if (owner > 0)
                    return owner
            } catch (_: Exception) {
            }
        }
        return socket.uid
    }

    private fun packageForUid(packages: PackageManager, uid: Int, selfPackage: String): String? {
        val names = packages.getPackagesForUid(uid) ?: return null
        return names.firstOrNull { it != selfPackage && it.isNotEmpty() }
    }

    private fun appLabel(packages: PackageManager, packageName: String): String {
        return try {
            val info = packages.getApplicationInfo(packageName, 0)
            packages.getApplicationLabel(info)?.toString()?.ifBlank { packageName } ?: packageName
        } catch (_: Exception) {
            packageName
        }
    }

    private fun tunnelAddresses(): Set<String> {
        val addresses = HashSet<String>()
        val interfaces = NetworkInterface.getNetworkInterfaces() ?: return addresses
        for (network in interfaces) {
            val name = network.name?.lowercase() ?: continue
            if (!name.startsWith("tun") && !name.startsWith("wg") && name != "vpn")
                continue
            val inetAddresses = network.inetAddresses ?: continue
            for (address in inetAddresses) {
                val host = address.hostAddress?.substringBefore('%') ?: continue
                val normalized = normalizeIp(host)
                if (normalized.isNotEmpty())
                    addresses.add(normalized)
            }
        }
        return addresses
    }

    private fun readSockets(path: String, ipv6: Boolean, udp: Boolean): List<ProcSocket> {
        val file = File(path)
        if (!file.canRead())
            return emptyList()
        val rows = mutableListOf<ProcSocket>()
        file.bufferedReader().useLines { lines ->
            lines.drop(1).forEach { line ->
                parseLine(line, ipv6, udp)?.let { rows.add(it) }
            }
        }
        return rows
    }

    private fun parseLine(line: String, ipv6: Boolean, udp: Boolean): ProcSocket? {
        val parts = line.trim().split(Regex("\\s+"))
        if (parts.size < 8)
            return null
        val local = parseEndpoint(parts[1], ipv6) ?: return null
        val remote = parseEndpoint(parts[2], ipv6) ?: return null
        val state = parts[3].toIntOrNull(16) ?: return null
        if (!udp && state != 0x01 && state != 0x02 && state != 0x03)
            return null
        if (remote.second == 0)
            return null
        val uid = parts[7].toIntOrNull() ?: return null
        return ProcSocket(local.first, local.second, remote.first, remote.second, uid, udp)
    }

    private fun parseEndpoint(token: String, ipv6: Boolean): Pair<String, Int>? {
        val colon = token.lastIndexOf(':')
        if (colon <= 0)
            return null
        val ip = if (ipv6) parseV6(token.substring(0, colon)) else parseV4(token.substring(0, colon))
        val port = token.substring(colon + 1).toIntOrNull(16) ?: return null
        if (ip.isNullOrEmpty())
            return null
        return ip to port
    }

    private fun parseV4(hex: String): String? {
        if (hex.length != 8)
            return null
        val value = hex.toLongOrNull(16) ?: return null
        return "${value and 0xff}.${(value shr 8) and 0xff}.${(value shr 16) and 0xff}.${(value shr 24) and 0xff}"
    }

    private fun parseV6(hex: String): String? {
        if (hex.length != 32)
            return null
        val bytes = ByteArray(16)
        for (word in 0 until 4) {
            val value = hex.substring(word * 8, word * 8 + 8).toLongOrNull(16)?.toInt() ?: return null
            bytes[word * 4] = (value and 0xff).toByte()
            bytes[word * 4 + 1] = ((value shr 8) and 0xff).toByte()
            bytes[word * 4 + 2] = ((value shr 16) and 0xff).toByte()
            bytes[word * 4 + 3] = ((value shr 24) and 0xff).toByte()
        }
        return try {
            InetAddress.getByAddress(bytes).hostAddress
        } catch (_: Exception) {
            null
        }
    }

    private fun normalizeIp(ip: String): String {
        val bare = ip.substringBefore('%').trim()
        if (bare.isEmpty())
            return ""
        return try {
            InetAddress.getByName(bare).hostAddress?.lowercase() ?: bare.lowercase()
        } catch (_: Exception) {
            bare.lowercase()
        }
    }

    private fun isIgnored(ip: String): Boolean {
        return ip.isEmpty() || ip == "0.0.0.0" || ip == "127.0.0.1" || ip == "::" || ip == "::1" || ip == "0:0:0:0:0:0:0:1"
    }

    private fun unsupported(limitation: String): String {
        return JSONObject()
            .put("supported", false)
            .put("platform", "android")
            .put("limitation", limitation)
            .put("connections", JSONArray())
            .toString()
    }

    private data class ProcSocket(
        val local: String,
        val localPort: Int,
        val remote: String,
        val remotePort: Int,
        val uid: Int,
        val udp: Boolean
    )
}

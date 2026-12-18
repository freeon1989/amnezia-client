import java.io.File
import org.amnezia.vpn.VpnConfigPayload
import org.amnezia.vpn.util.net.AndroidRouteBudget
import org.amnezia.vpn.util.net.isBinderTransactionTooLarge
import org.amnezia.vpn.util.net.InetNetwork
import org.amnezia.vpn.util.net.IpRange
import org.amnezia.vpn.util.net.IpRangeSet

private class TransactionTooLargeException(message: String) : Exception(message)

fun main() {
    val directory = File.createTempFile("vpn-config", "").apply {
        delete()
        mkdirs()
    }
    try {
        val small = """{"protocol":"awg","splitTunnelType":0}"""
        check(VpnConfigPayload.stageIfNeeded(directory, small) == small)
        check(!File(directory, VpnConfigPayload.fileName).exists())
        check(VpnConfigPayload.resolve(directory, small) == small)

        val cidr = "203.0.113.1/32"
        val many = buildString {
            append("""{"protocol":"awg","splitTunnelType":2,"splitTunnelSites":[""")
            val count = 8703
            repeat(count) { index ->
                if (index > 0)
                    append(',')
                append('"')
                append(cidr)
                append('"')
            }
            append("]}")
        }
        check(many.length > VpnConfigPayload.maxInlineChars)
        check(VpnConfigPayload.stageIfNeeded(directory, many) == VpnConfigPayload.token)
        check(VpnConfigPayload.resolve(directory, VpnConfigPayload.token) == many)
        check(VpnConfigPayload.resolve(directory, "file:/etc/passwd") == "file:/etc/passwd")
        check(VpnConfigPayload.resolve(File(directory, "missing"), VpnConfigPayload.token).isEmpty())

        val wrapped = IllegalStateException("establish", TransactionTooLargeException("binder"))
        check(wrapped.isBinderTransactionTooLarge())
        check(!IllegalStateException("permission").isBinderTransactionTooLarge())
        check(!Exception("other").isBinderTransactionTooLarge())

        check(AndroidRouteBudget.legacyExpansionFits(0))
        check(AndroidRouteBudget.legacyExpansionFits(AndroidRouteBudget.maxLegacyIncludeRoutes))
        check(!AndroidRouteBudget.legacyExpansionFits(AndroidRouteBudget.maxLegacyIncludeRoutes + 1))

        val ranges = IpRangeSet()
        ranges.add(IpRange(InetNetwork("0.0.0.0", 0)))
        ranges.add(IpRange(InetNetwork("2000::", 3)))
        repeat(8703) { index ->
            val address = 0xC6120000 + index * 2
            val text = "${address shr 24 and 0xFF}.${address shr 16 and 0xFF}." +
                "${address shr 8 and 0xFF}.${address and 0xFF}"
            ranges.remove(IpRange(InetNetwork(text, 32)))
        }
        val expanded = ranges.subnets().size
        check(expanded > AndroidRouteBudget.maxLegacyIncludeRoutes) {
            "expected the legacy complement of 8703 exclusions to exceed the route budget, got $expanded"
        }
    } finally {
        directory.deleteRecursively()
    }
}

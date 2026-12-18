package org.amnezia.vpn.util.net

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

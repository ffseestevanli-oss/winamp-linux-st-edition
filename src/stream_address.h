#pragma once

#include <QHostAddress>

// Blocks SSRF: rejects loopback / RFC1918 / link-local (incl. 169.254.169.254) / multicast /
// unspecified targets so a malicious playlist or redirecting stream can't reach internal
// services. Deliberately does NOT use QHostAddress::isGlobal()/isSiteLocal() - on Qt6 those
// do not treat 10/8, 172.16/12, or 192.168/16 as non-global, which would leave the RFC1918
// case (the report's own `http://192.168.1.1/reboot` example) unguarded. toIPv4Address()
// also normalizes IPv4-mapped IPv6 literals (::ffff:10.0.0.1) onto the same range checks.
inline bool isDisallowedStreamAddress(const QHostAddress &addr) {
    if (addr.isNull() || addr.isLoopback() || addr.isLinkLocal() ||
        addr.isMulticast() || addr.isBroadcast() || addr.isUniqueLocalUnicast()) {
        return true;
    }
    bool isV4 = false;
    quint32 v4 = addr.toIPv4Address(&isV4);
    if (isV4) {
        if (v4 == 0) return true;                            // 0.0.0.0 (unspecified)
        if ((v4 & 0xFF000000u) == 0x0A000000u) return true;   // 10.0.0.0/8
        if ((v4 & 0xFFF00000u) == 0xAC100000u) return true;   // 172.16.0.0/12
        if ((v4 & 0xFFFF0000u) == 0xC0A80000u) return true;   // 192.168.0.0/16
    }
    return false;
}

package org.amnezia.vpn

import org.json.JSONObject
import org.amnezia.vpn.protocol.Protocol
import org.amnezia.vpn.protocol.awg.Awg
import org.amnezia.vpn.protocol.openvpn.OpenVpn
import org.amnezia.vpn.protocol.wireguard.Wireguard
import org.amnezia.vpn.protocol.xray.Xray

enum class VpnProto(
    val label: String,
    val processName: String,
    val serviceClass: Class<out AmneziaVpnService>
) {
    WIREGUARD(
        "WireGuard",
        "org.amnezia.vpn:amneziaAwgService",
        AwgService::class.java
    ) {
        override fun createProtocol(): Protocol = Wireguard()
    },

    AWG(
        "AmneziaWG",
        "org.amnezia.vpn:amneziaAwgService",
        AwgService::class.java
    ) {
        override fun createProtocol(): Protocol = Awg()
    },

    OPENVPN(
        "OpenVPN",
        "org.amnezia.vpn:amneziaOpenVpnService",
        OpenVpnService::class.java
    ) {
        override fun createProtocol(): Protocol = OpenVpn()
    },

    XRAY(
        "XRay",
        "org.amnezia.vpn:amneziaXrayService",
        XrayService::class.java
    ) {
        override fun createProtocol(): Protocol = Xray.instance
    },

    SSXRAY(
        "SSXRay",
        "org.amnezia.vpn:amneziaXrayService",
        XrayService::class.java
    ) {
        override fun createProtocol(): Protocol = Xray.instance
    },

    // VpnState persists enum ordinals. Append new entries, never reorder them.
    HY2(
        "Hysteria 2",
        "org.amnezia.vpn:amneziaXrayService",
        XrayService::class.java
    ) {
        override fun createProtocol(): Protocol = Xray.instance
    };

    private var _protocol: Protocol? = null
    val protocol: Protocol
        get() {
            if (_protocol == null) _protocol = createProtocol()
            return _protocol ?: throw AssertionError("Set to null by another thread")
        }

    protected abstract fun createProtocol(): Protocol

    companion object {
        fun fromConfig(config: JSONObject): VpnProto {
            val engine = get(config.getString("protocol"))
            return if (engine == XRAY && config.optString("amneziaContainer") == "amnezia-hy2") HY2 else engine
        }

        fun get(protocolName: String): VpnProto = VpnProto.valueOf(protocolName.uppercase())
    }
}

// A standalone imported profile already contains the protocol in its title.
internal fun vpnDisplayTitle(server: String?, protocol: String?): String {
    val name = server?.takeIf { it.isNotBlank() } ?: "AmneziaVPN"
    if (protocol.isNullOrBlank()) return name
    if (protocol == VpnProto.HY2.label) {
        if (name == protocol || name.startsWith("$protocol — ")) return name
        return "$protocol · $name"
    }
    return "$name $protocol"
}

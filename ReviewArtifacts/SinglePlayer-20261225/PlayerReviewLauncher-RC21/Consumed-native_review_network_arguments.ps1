# Keep the local message bus for automation, but disable LAN discovery and
# messaging listeners. These overrides apply only to this review process.
@(
    '-UDPMESSAGING_TRANSPORT_ENABLE=0'
    '-ini:Engine:[/Script/UdpMessaging.UdpMessagingSettings]:EnableTransport=False'
    '-ini:Engine:[/Script/UdpMessaging.UdpMessagingSettings]:EnabledByDefault=False'
    '-ini:Engine:[/Script/TcpMessaging.TcpMessagingSettings]:EnableTransport=False'
)

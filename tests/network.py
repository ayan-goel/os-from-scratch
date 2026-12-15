from boot import machine
NIC=("-netdev","user,id=eth","-device","virtio-net-device,netdev=eth")
with machine(*NIC) as run:
    run("ARP 10.0.2.2 = 52550a000202","net")
    run("reply from 10.0.2.2 seq=1","ping 10.0.2.2")
    run("ping: address unavailable","ping 300.0.0.1")
    run("DNS example.com = ","dns example.com")
    run("DNS lookup failed","dns no-such-summit.invalid")
print("PASS virtio-net ARP gateway")

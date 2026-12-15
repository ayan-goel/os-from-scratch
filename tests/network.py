from boot import machine
NIC=("-netdev","user,id=eth","-device","virtio-net-device,netdev=eth")
with machine(*NIC) as run:
    run("ARP 10.0.2.2 = 52550a000202","net")
print("PASS virtio-net ARP gateway")

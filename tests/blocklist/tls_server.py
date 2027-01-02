# A server with a certificate nobody trusts, for blocklist_test.cpp. usage: tls_server.py <folder>
# It writes port.txt there, and ends when there is a file named stop (or after five minutes).
import os, ssl, socket, subprocess, sys, threading, time
d = os.path.abspath(sys.argv[1])
subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-keyout", d + "/k.pem", "-out", d + "/c.pem", "-days", "2",
                "-subj", "/CN=localhost"], check=True, capture_output=True)
c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
c.load_cert_chain(d + "/c.pem", d + "/k.pem")
s = socket.create_server(("127.0.0.1", 0))
def end():
    until = time.time() + 300
    while time.time() < until and not os.path.exists(d + "/stop"):
        time.sleep(0.3)
    os._exit(0)
threading.Thread(target=end, daemon=True).start()
with open(d + "/port.tmp", "w") as f:
    f.write(str(s.getsockname()[1]))
os.replace(d + "/port.tmp", d + "/port.txt")
def one(k):
    try:
        with c.wrap_socket(k, server_side=True) as t:
            t.recv(4096)
            t.sendall(b"HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}")
    except OSError:
        pass
while True:
    threading.Thread(target=one, args=(s.accept()[0],), daemon=True).start()

"""Interactive console and small Python client. No third party dependencies."""
import argparse
import socket

class Client:
    def __init__(self,port=7481):
        self.port=port
        self.open()
    def open(self):
        self.sock=socket.create_connection(('127.0.0.1',self.port),timeout=10)
        self.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
        self.reader=self.sock.makefile('rb')
        if self.command("CACHECRAFT 1")!='OK':
            raise ConnectionError('Handshake failed')
    def command(self,line):
        if '\n' in line or '\r' in line:raise ValueError('Single line required')
        self.sock.sendall((line+'\n').encode())
        result=self.reader.readline()
        if not result:raise ConnectionError('Connection closed')
        return result[:-1].decode()
    def close(self):
        self.reader.close()
        self.sock.close()
    def __enter__(self):return self
    def __exit__(self,*args):self.close()

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--port',type=int,default=7481)
    args=parser.parse_args()
    print('CacheCraft | SET key "value" [ttl_ms] · GET · TTL · DEL · STATS · SAVE · EXIT')
    while True:
        try:
            line=input('cache> ')
            if line.strip().upper()=='EXIT':break
            if line.strip():
                with Client(args.port) as c:print(c.command(line))
        except (KeyboardInterrupt,EOFError):break
        except OSError as e:print('Check that cachecraft.exe is running.',e)


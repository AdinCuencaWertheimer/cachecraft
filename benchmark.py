"""Repeatable loopback benchmark. Always starts an isolated, disposable instance."""
from concurrent.futures import ThreadPoolExecutor
from contextlib import contextmanager
from pathlib import Path
import tempfile,socket,subprocess,time,statistics,json,os
from client import Client

@contextmanager
def server(cap=10000,file=None):
    with tempfile.TemporaryDirectory() as temp:
        with socket.socket() as sock:
            sock.bind(('127.0.0.1',0))
            port=sock.getsockname()[1]
        proc=subprocess.Popen([str(Path('cachecraft.exe').resolve()),str(port),str(cap),
            str(file or Path(temp)/'test.snapshot')],stdout=subprocess.DEVNULL,
            creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        try:
            for _ in range(80):
                if proc.poll()!=None:raise RuntimeError('Server failed to start')
                try:
                    with Client(port) as c:
                        assert c.command('PING')=='PONG'
                    break
                except OSError:time.sleep(.05)
            else:raise TimeoutError()
            yield port
        finally:
            proc.terminate()
            proc.wait(timeout=10)

def load(port,workers=4,count=2000):
    def worker(i):
        lat=[]
        with Client(port) as c:
            for n in range(count):
                key=f'w{i}:{n%500}'
                cmd='SET '+key+' '+'v'*64 if n%5==0 else 'GET '+key
                t=time.perf_counter_ns()
                reply=c.command(cmd)
                lat.append((time.perf_counter_ns()-t)/1000)
                assert reply in ('OK','VALUE '+'v'*64),reply
        return lat
    with Client(port) as c:
        for i in range(workers):
            for k in range(500):
                assert c.command(f'SET w{i}:{k} '+'v'*64)=='OK'
    start=time.perf_counter()
    with ThreadPoolExecutor(workers) as pool:
        elapsed=[t for results in pool.map(worker,range(workers)) for t in results]
    duration=time.perf_counter()-start
    return dict(clients=workers,commands=len(elapsed),seconds=round(duration,4),
        ops_per_second=round(len(elapsed)/duration),median_us=round(statistics.median(elapsed),1),
        p95_us=round(statistics.quantiles(elapsed,n=100)[94],1))

if __name__=='__main__':
    results=[]
    for workers in [1,4,8]:
        with server() as port:
            results.append(load(port,workers))
            print(results[-1],flush=True)
    Path('benchmark.json').write_text(json.dumps(results,indent=2))


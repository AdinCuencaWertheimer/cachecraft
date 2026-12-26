import unittest,time,tempfile,json,subprocess
from pathlib import Path
from urllib.request import urlopen
from benchmark import server,load
from client import Client

class Tests(unittest.TestCase):
    def test_lru(self):
        with server(2) as port,Client(port) as c:
            for cmd,reply in [('SET a 1','OK'),('SET b 2','OK'),('GET a','VALUE 1'),('SET c 3','OK'),('GET b','NIL'),('GET a','VALUE 1'),('DEL a','1'),('DEL a','0')]:
                self.assertEqual(c.command(cmd),reply)
            self.assertEqual(json.loads(c.command('STATS'))['evicted'],1)
    def test_expiry(self):
        with server() as port,Client(port) as c:
            c.command('SET short x 200')
            c.command('SET permanent p 200')
            c.command('SET permanent q')
            time.sleep(.35)
            self.assertEqual(c.command('GET short'),'NIL')
            self.assertEqual(c.command('TTL permanent'),'-1')
            self.assertEqual(json.loads(c.command('STATS'))['expired'],1)
    def test_validation(self):
        with server() as port,Client(port) as c:
            for cmd in ['SET key v -1','SET key v 0','SET key v 2x','SET key','GET','SET a '+'x'*16385]:
                self.assertTrue(c.command(cmd).startswith('ERR'))
            self.assertEqual(c.command('SET key ""'),'OK')
            self.assertEqual(c.command('GET key'),'VALUE ')
    def test_recovery(self):
        with tempfile.TemporaryDirectory() as d:
            file=Path(d)/'cache'
            with server(3,file) as port,Client(port) as c:
                c.command('SET a older')
                c.command('SET b "cold tea"')
                c.command('SET c gone 150')
                self.assertEqual(c.command('SAVE'),'OK')
                c.command('GET a')
                self.assertEqual(c.command('SAVE'),'OK')
            time.sleep(.25)
            with server(3,file) as port,Client(port) as c:
                self.assertEqual(c.command('GET c'),'NIL')
                c.command('SET d 4')
                c.command('SET e 5')
                self.assertEqual(c.command('GET b'),'NIL')
                self.assertEqual(c.command('GET a'),'VALUE older')
    def test_http(self):
        with server() as port,Client(port) as c:
            c.command('SET private secret')
            with urlopen(f'http://127.0.0.1:{port}/stats') as r:
                raw=r.read()
            self.assertNotIn(b'secret',raw)
            self.assertEqual(json.loads(raw)['keys'],1)
    def test_native_console(self):
        with server() as port:
            r=subprocess.run([str(Path('cachecraft.exe').resolve()),'--cli',str(port)],
                input='SET key "two words"\nGET key\nEXIT\n',text=True,capture_output=True,timeout=10)
            self.assertIn('VALUE two words',r.stdout)
    def test_concurrent(self):
        with server() as port:
            self.assertEqual(load(port,4,100)['commands'],400)


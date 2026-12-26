"""Optional dashboard integration test with live synthetic traffic."""
from playwright.sync_api import sync_playwright
from benchmark import server
from client import Client
import time
with server(1000) as port,sync_playwright() as pw,Client(port) as c:
    browser=pw.chromium.launch(channel='chrome')
    page=browser.new_page(viewport={'width':1330,'height':1060})
    page.goto(f'http://127.0.0.1:{port}/')
    page.get_by_text('Key capacity').wait_for()
    page.get_by_text('15s',exact=True).click()
    for i in range(1100):
        c.command(f'SET sample{i} sample_value')
    for i in range(100,370):c.command(f'DEL sample{i}')
    for i in range(370,450):c.command(f'SET sample{i} temp 450')
    for i in range(450,600):c.command(f'SET sample{i} clock 90000')
    for j,count in enumerate([80,120,115,190,145,110,240,160,200,130,90,220,180,140,210,165]):
        start=time.monotonic()
        for i in range(count):
            c.command('GET sample'+str(300 if i%7==0 else 600+i))
        for i in range((j*31)%80+15):
            c.command(f'SET sample{600+i} updated')
        time.sleep(max(0,1.02-(time.monotonic()-start)))
    c.command('SAVE')
    page.wait_for_timeout(1200)
    assert 'Connected' in page.locator('body').inner_text()
    page.screenshot(path='preview.png',full_page=True)
    page.set_viewport_size({'width':390,'height':920})
    assert page.evaluate('document.body.scrollWidth<=innerWidth')
    browser.close()
    print('Dashboard passed')

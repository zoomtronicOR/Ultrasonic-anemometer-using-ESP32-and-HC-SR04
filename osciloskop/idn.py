import pyvisa
rm = pyvisa.ResourceManager('@py')
res = [r for r in rm.list_resources() if '0x0400' in r.upper().replace('0X', '0x') or '1024' in r]
print('resursi:', rm.list_resources())
s = rm.open_resource(res[0], timeout=3000)
print(s.query('*IDN?').strip())

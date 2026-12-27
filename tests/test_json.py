import json
import subprocess

def unique(pairs):
    result = {}
    for key, value in pairs:
        assert key not in result, key
        result[key] = value
    return result

output = subprocess.check_output(['dist/Debug/GNU-Linux/epsolar_mqtt', '--simulate', '--stdout', '--once'], text=True)
packet = json.loads(next(line for line in output.splitlines() if line.startswith('{')), object_pairs_hook=unique)
assert packet['version'] == '4.0'
assert packet['topic'] == 'SCC/SIM/1/DATA'
assert isinstance(packet['loadIsOn'], bool)
assert packet['chargerRunning'] == 'Yes'
assert packet['pvPower'] > 0
print('JSON smoke test passed')

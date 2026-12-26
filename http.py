"""Run against an isolated instance with a fresh database."""
import json
import math
import statistics
import subprocess
import sys
import time
from pathlib import Path

base = '--base' in sys.argv
folder = Path('test_results') / ('base' if base else 'http')
folder.mkdir(parents=True, exist_ok=True)
api = '/api/v1.1'
calc = '/works/calc-individual'
hist = '/works/history-individual'
tests = '/admin/run-tests-individual'


def call(label, route, token='', body=None, expected=200):
    path = route if route == '/health' else api + route
    args = ['curl.exe', '-H', 'Expect:', '-sS', '--max-time', '30', '--noproxy', '*',
            '-H', 'Content-Type: application/json']
    if token:
        args += ['-H', 'Authorization: Bearer ' + token]
    data = None
    if body is not None:
        data = (body if isinstance(body, str) else json.dumps(body)).encode()
        args += ['--data-binary', '@-']
    raw = subprocess.check_output(args + ['-i', 'http://127.0.0.1:8080' + path], input=data)
    head, payload = raw.split(b'\r\n\r\n', 1)
    status = int(head.split()[1])
    result = json.loads(payload) if payload.startswith((b'[',b'{')) else None
    if isinstance(result, dict) and 'token' in result:
        payload = payload.replace(result['token'].encode(), b'[REDACTED]')
    (folder / (label + '.http')).write_bytes(head + b'\r\n\r\n' + payload)
    print(label, 'POST' if data else 'GET', path, status, flush=True)
    assert status == expected, payload[:200]
    return result


if __name__ == '__main__':
    call('health', '/health')
    user, admin = [call(u, '/auth/login', body=dict(username=u, password=u))['token']
                   for u in ('user1', 'admin1')]
    call('demo', '/works/calc', user, {'data': [2, 4, 4, 6, 9]})
    call('profile', '/auth/profile', user)
    call('users-denied', '/auth/users', user, expected=403)
    call('users', '/auth/users', admin)
    call('stats-denied', '/admin/stats', user, expected=403)
    call('stats', '/admin/stats', admin)
    call('counters', '/counters')
    call('public-history', '/history')
    system = call('system', '/admin/run-tests', admin)
    assert system['passed'] == system['total_tests'] == 20
    if base:
        call('roi', calc, user, dict(marketing_spend=10000, attributed_revenue=25000,
                                     agency_fee=1500, production_cost=500, period_days=30))
        call('history', hist, user)
        sys.exit()

    issued = time.monotonic()
    call('wrong-password', '/auth/login', body=dict(username='user1',password='wrong'), expected=401)
    call('invalid-token', calc, 'invalid', dict(sample=[1]), 401)
    samples = [[2,4,4,6,9], [4,1,3,2], [1,2,3,4,5], [-5,-3,-1], [1.5,2.5,3.5],
               [5]*4, [10], [1,2,3,4], [1,1,2,2,3]]
    for i, x in enumerate(samples, 1):
        output = call(f'T{i:02}', calc, user, dict(sample=x))
        modes = statistics.multimode(x) if len(set(x)) < len(x) else []
        ref = dict(count=len(x), sum=sum(x), mean=statistics.mean(x), minimum=min(x),
                   maximum=max(x), range=max(x)-min(x), median=statistics.median(x),
                   variance=statistics.pvariance(x), stddev=statistics.pstdev(x))
        assert output.keys() == ref.keys() | {'modes'} and output['modes'] == modes
        assert all(math.isclose(output[k], v, rel_tol=1e-13) for k,v in ref.items())
    history = call('history', hist, user)
    assert [r['input']['sample'] for r in history] == samples[::-1]
    assert call('admin-history', hist, admin) == []
    for i, body in enumerate(['{"sample":[]}', '{}', '{"sample":5}', '{"sample":[1,"3",5]}',
                              '{"sample":[1,null]}', '{"sample":[true,2]}', '{"sample":[1e151]}',
                              '{"sample":[1,]}', dict(sample=[1]*100001), '{"sample":[01]}',
                              '{"sample":[1]}x', '{"sample":[false]}', '{"sample":[1e9999]}',
                              '{"sample":[1],"sample":[2]}', '{"sample":[+1]}'], 1):
        assert call(f'E{i:02}', calc, user, body, 400)['error']
    assert call('after-errors', hist, user) == history
    call('no-token', calc, body={'sample':[10]}, expected=401)
    call('no-history', hist, expected=401)
    call('no-tests', tests, expected=401)
    call('forbidden', tests, user, expected=403)
    call('oversize', calc, user, ' ' * (8*1024*1024+1), 413)
    assert call('max', calc, user, dict(sample=[1]*100000))['sum'] == 100000
    call('mixed', '/works/calc-individual', user, dict(sample=[-2.5,0,3.5]))
    assert len(call('limit', hist+'?limit=1', user)) == 1
    assert len(call('demo-history', '/works/history', user)) == 1
    assert len(call('filtered', '/history')) == 1
    assert call('single', calc, user, dict(sample=[10]))['count'] == 1
    report = call('individual', tests, admin)
    assert report['passed'] == report['total_tests'] == len(report['test_cases']) == 20
    if '--expiry' in sys.argv:
        time.sleep(max(0, 302 - (time.monotonic()-issued)))
        call('expired', calc, user, dict(sample=[1]), 401)
    print('PASS')

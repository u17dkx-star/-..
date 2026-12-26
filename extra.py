from http import call, calc, hist, statistics, math
user=call('extra-login','/auth/login',body=dict(username="user1",password="user1"))['token']
for i,b in enumerate(['{"sample":[-01]}','{"sample":[0.]}','{"sample":[.1]}','{"sample":[-]}','{"sample":[1.e2]}','{"sample":[NaN]}','{"sample":[Infinity]}','{"sample":[[2]]}','{"sample":[0,1]}{}','{"sample":[{}]}','{"sample":[1,2]', '{"sample":[1,2],"x":3}'],16):
    call(f'E{i:02}',calc,user,b,400)
for i,x in enumerate([[1e150,-1e150],[1e16,1,-1e16],[.1]*3,[1e12+1,1e12+2,1e12+3]],1):
    r=call(f'precision{i}',calc,user,{'sample':x})
    assert math.isclose(r['variance'],statistics.pvariance(x),rel_tol=1e-13)
    assert r['sum']==math.fsum(x)
call('refresh','/auth/refresh',user,{})
call('logout','/auth/logout',user,{})
call('logged-out',hist,user,expected=401)
print('PASS')

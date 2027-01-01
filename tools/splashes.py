#!/usr/bin/env python3
"""What the big splashes cost in a fight test on water: python3 -I tools/splashes.py <frames.txt, or a fight's file of tools/fights.sh>...
A splash: 1,500 loose corners more than six pictures before."""
import sys,statistics as S
for path in sys.argv[1:]:
    L=open(path).read().split('\n'); h=L[0].split(); R=[dict(zip(h,map(int,l.split()))) for l in L[1:] if len(l.split())==len(h)]
    i=next(k for k,r in enumerate(R) if r['health1']>0 and r['draws']>150); R=R[i+160:-60]
    on=[k for k in range(12,len(R)-40) if R[k]['corners']-R[k-6]['corners']>1500 and all(R[j]['corners']-R[j-6]['corners']<=1500 for j in range(max(6,k-30),k))]
    print(path,len(R),'pictures, big splashes at',[(R[k]['number'],max(r['corners'] for r in R[k:k+30])) for k in on])
    if not on: continue
    cols=[c for c in h if not c.endswith('_at') and c not in('number','at_ms','way','health1','health2','slots','held','corners','draws','flat','made','stayed','stalls')]
    B=[r for k in on for r in R[k-12:k-4]]; A=[r for k in on for r in R[k-3:k+25]]
    m=lambda Q,c:S.mean(r[c] for r in Q)/1e3
    print('   before > splash:',' '.join('%s %.1f>%.1f'%(c,m(B,c),m(A,c)) for c in('game','step','draw','gs','picture','chip')),'| game most %.1f, over 16.7: %d%% > %d%%, stayed too long %d'%(max(r['game'] for r in A)/1e3,100*sum(r['game']>16700 for r in B)/len(B),100*sum(r['game']>16700 for r in A)/len(A),sum(r['stayed']>1 for r in A)))
    print('   grows most:',' '.join('%s %+.2f'%(c,m(A,c)-m(B,c)) for c in sorted(cols,key=lambda c:m(B,c)-m(A,c))[:14]))
    k=on[0]; print('   the first, picture by picture (game,step,draw,gs,corners):',[(round(r['game']/1e3,1),round(r['step']/1e3,1),round(r['draw']/1e3,1),round(r['gs']/1e3,1),r['corners']) for r in R[k-6:k+12]])

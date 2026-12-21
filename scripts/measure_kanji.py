import sys, math
from PIL import Image
im=Image.open(sys.argv[1]).convert('RGB'); px=im.load()
names="子丑寅卯辰巳午未申酉戌亥"
TEAL=(87,165,162)
def near(c,t,tol=40): return all(abs(a-b)<=tol for a,b in zip(c,t))
res=[]
for i,n in enumerate(names):
    th=math.radians(30*i); ex=130+90*math.sin(th); ey=130-90*math.cos(th)
    xs=[];ys=[]
    for y in range(int(ey)-16,int(ey)+17):
        for x in range(int(ex)-16,int(ex)+17):
            if 0<=x<260 and 0<=y<260 and math.hypot(x-130,y-130)<103 and near(px[x,y],TEAL):
                xs.append(x);ys.append(y)
    if not xs: print(n,'(none: current/white?)'); continue
    cx=(min(xs)+max(xs)+1)/2; cy=(min(ys)+max(ys)+1)/2
    res.append((cx-ex,cy-ey))
    print(n,'expected (%.1f,%.1f)'%(ex,ey),'bbox centre (%.1f,%.1f)'%(cx,cy),'err (%.1f,%.1f)'%(cx-ex,cy-ey),'size',max(xs)-min(xs)+1,'x',max(ys)-min(ys)+1)
print('mean err (%.2f, %.2f)'%(sum(r[0] for r in res)/len(res), sum(r[1] for r in res)/len(res)))

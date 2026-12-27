"""Swept, closed crystal feathers for the two independently hinged R5 wings."""
import math

# Cubic centre lines in the 1672x941 concept's left half, half-width, depth layer.
# The long primaries fan out behind shorter coverts and the raised shoulder cap.
FEATHERS = (
    ((624,462),(470,286),(205,338),(87,41), 61, 0),
    ((605,481),(417,345),(190,500),(36,185), 55, 0),
    ((615,491),(435,397),(274,631),(85,458), 50, 0),
    ((613,499),(459,447),(340,678),(179,637), 44, 0),
    ((612,515),(481,487),(363,613),(319,753), 43, 0),
    ((650,557),(548,513),(408,707),(473,874), 41, 0),
    ((677,591),(618,544),(525,741),(575,840), 32, 0),
    ((709,613),(636,597),(602,748),(647,810), 26, 0),
    ((764,653),(702,618),(660,699),(711,780), 23, 0),
    ((650,465),(542,299),(452,388),(331,218), 34, 1),
    ((633,490),(539,413),(451,490),(350,384), 29, 1),
    ((651,505),(530,442),(472,561),(338,468), 35, 1),
    ((629,527),(551,484),(436,623),(376,608), 28, 1),
    ((682,579),(568,516),(535,666),(498,691), 27, 1),
    ((694,595),(594,571),(566,696),(559,752), 21, 1),
    ((724,625),(637,585),(604,674),(609,733), 19, 1),
    ((738,637),(699,597),(633,641),(641,687), 15, 2),
    ((816,701),(761,623),(688,645),(632,533), 23, 2),
    ((756,646),(643,585),(608,478),(573,404), 23, 2),
    ((794,669),(742,628),(678,620),(695,549), 15, 3),
    ((817,700),(819,647),(779,659),(748,615), 16, 3),
    ((801,680),(756,644),(721,673),(693,645), 13, 3),
)


def meshes(mirror):
    body, rim = [], []
    # Double bevel on both faces, with a narrow luminous leading facet.
    profile = ((-1,0),(-.96, .25),(-.28,1),(.86,.37),(1,0),(.86,-.37),(-.28,-1),(-.96,-.25))
    for index, (a,b,c,d,w,layer) in enumerate(FEATHERS):
        def section(t):
            r = 1-t
            x,y = (r**3*p + 3*r*r*t*q + 3*r*t*t*l + t**3*m for p,q,l,m in zip(a,b,c,d))
            dx,dy = (r*r*(q-p)+2*r*t*(l-q)+t*t*(m-l) for p,q,l,m in zip(a,b,c,d))
            width = w * math.sin(math.pi*t)**.82 * (1.13-.32*t) if 0<t<1 else 0
            length = math.hypot(dx,dy)
            z = layer*4.6 + .25*(index%4) + 6*math.sin(t*math.pi) + 7*t
            ring = []
            for h,k in profile:
                px,py = x-dy/length*h*width,y+dx/length*h*width
                pos = (mirror*(817-px)*.198,(676-py)*.198,-z-k*width*.053)
                # UVs follow each feather along its spine, continuous through every section.
                uv = ((index*.317)%1 + t*.85, (index*.139)%1 + h*.145 + .08*t)
                ring.append((pos,uv))
            return ring

        prev = section(0)
        steps = 22 if layer<2 else 15
        for i in range(1,steps+1):
            cur = section(i/steps)
            for j in range(len(profile)):
                n = (j+1)%len(profile)
                out = rim if j in (0,7) and layer<3 else body
                triangles=[]
                if i>1:
                    triangles.append((prev[j],prev[n],cur[j]))
                if i<steps:
                    triangles.append((prev[n],cur[n],cur[j]))
                for tri in triangles:
                    out.append(tri if mirror>0 else tri[::-1])
            prev=cur
    return body,rim

namespace wild=city::wild;
void passages(int room,const rm::Plan& p,const rm::House& h) {
    P X{h.along[0],0,h.along[1]},Z{X.z,0,-X.x},origin=point(h.o);
    auto axes=[&](P q){return (X*q.x+Z*q.z+P{0,q.y,0})*434;};
    auto feet=[&](P q){P w=origin+axes(q);return wild::P{w.x,w.y,w.z};};
    for(unsigned i=0;i<p.uses[1];++i) {
        auto& u=get<rm::Use>("USES")[p.uses[0]+i];
        string name(u.name,strnlen(u.name,16));
        bool neck=name.find("neck_")==0 || (name.size()>3 && name[0]=='n' && name[2]=='_' && name[1]>='1' && name[1]<='6');
        if(neck && u.reach<=-800) {
            string nextRoom=name.substr(name[1]=='e'?5:3);
            nextRoom=nextRoom.substr(0,nextRoom.find('#'));
            float angle=(-1000-u.reach)*.01745329252f;
            P along{sinf(angle),0,cosf(angle)},across{along.z,0,-along.x};
            for(float side:{-.19f,0.f,.19f})for(float step:{.045f,.108f,.173f}) {
                P a=point(u.p)+across*side;
                wild::step(-1,{},false);
                wild::step(room,feet(a-along*(step*.5f)),true);
                auto change=wild::step(room,feet(a+along*(step*.5f)),true);
                bool ok=change.cut && change.room>=0 && !strncmp(get<rm::Plan>("PLAN")[change.room].name,nextRoom.c_str(),16);
                if(ok) {
                    auto landed=change.move.point(feet(a+along*(step*.5f)));
                    auto after=wild::step(change.room,landed+change.move.vector(feet(along*step)-feet({})),true);
                    ok=!after.cut && !after.reset;
                }
                ++totals["neckTests"];
                fprintf(inventory,"%s,%s,%.3f,%.3f,%.3f,%d\n",place.c_str(),name.c_str(),a.x,a.y,a.z,int(ok));
                if(!ok)note("neck",a,step,0,-1,-1,name.c_str());
            }
        }
        if(place.find("kt_")!=0 || strncmp(u.name,"track_",6))continue;
        // Run each bore in both directions with the train absent.
        for(float sign:{-1.f,1.f}) {
            // The track mark is at midspan. On a gradient each end has its own height.
            P q{};
            bool found=false;
            for(unsigned k=0;k<p.uses[1];++k) {
                auto& entry=get<rm::Use>("USES")[p.uses[0]+k];
                if(!strncmp(entry.name,"neck_",5) && entry.p[0]*sign<0 && fabsf(entry.p[2]-u.p[2])<.01f) {
                    q=point(entry.p); q.x+=sign*.20f; found=true; break;
                }
            }
            require(found,"bore entry");
            P w=origin+axes(q);
            int count=0;
            for(;count<590;++count) {
                P to=w+X*(47*sign);
                cityphys::Walk step;
                step.from[0]=w.x;step.from[1]=w.y;step.from[2]=w.z;
                step.to[0]=to.x;step.to[1]=to.y;step.to[2]=to.z;
                auto end=cityphys::slide(step);
                P nextPos=point(end.pos);
                if(dot(nextPos-w,X)*sign<1)break;
                w=nextPos;
                auto floor=cityphys::under(w.x,w.y,w.z);
                if(fabsf(floor.y-w.y)>195)break;
                w.y=floor.y;
            }
            ++totals["boreTests"];
            P end{dot(w-origin,X)/434,(w.y-origin.y)/434,dot(w-origin,Z)/434};
            fprintf(inventory,"%s,bore,%.3f,%.3f,%.3f,%d\n",place.c_str(),end.x,end.y,end.z,count);
            if(sign*end.x<31.8f)note("bore",end,sign);
        }
    }
}

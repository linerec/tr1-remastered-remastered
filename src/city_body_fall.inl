// Eleven capsules. The shoulder girdle rides on the chest, hands with the forearms.
// Jolt's world is in metres from the middle of the town.
constexpr int link[] = {-1,0,1,1,3,1,5,0,7,0,9};
constexpr int owner[] = {0,0,1,1,1,2,1,3,4,4,4,4,4,4,1,5,6,6,6,6,6,6,7,8,8,8,9,10,10,10};
struct Rag {
    Man* man = nullptr;
    J::Body* bone[11] = {};
    J::Constraint* joint[11] = {};
    Pose bind;
    float quiet = 0;
} rag[8];
void drop(Rag& r,J::PhysicsSystem* sys) {
    if (!r.man) return;
    if (sys) {
        auto& bi = sys->GetBodyInterfaceNoLock();
        for (auto c:r.joint) if (c) sys->RemoveConstraint(c);
        for (auto b:r.bone) if (b) { auto id=b->GetID(); bi.RemoveBody(id); bi.DestroyBody(id); }
    }
    r.man->rig = -1;
    r = {};
}
void clear(J::PhysicsSystem* sys) { for (auto& r:rag) drop(r,sys); }
void release(Man& m) {
    if (m.rig < 0) return;
    float c;
    std::unique_lock<std::mutex> lock;
    auto sys = cityphys::fallen(lock,c,clear);
    if (m.rig >= 0) drop(rag[m.rig],sys);
}
void joint(Rag& r,int i,V at,V forward,J::PhysicsSystem& sys) {
    J::Body &a = *r.bone[link[i]], &b = *r.bone[i];
    V way = b.GetRotation()*V::sAxisY();
    if (i == 4 || i == 6 || i == 8 || i == 10) {
        // Zero is straight, even if the limb was already bent when hit.
        V upper = a.GetRotation()*V::sAxisY();
        V axis = upper.Cross(way);
        if (axis.LengthSq() < .0064f) axis = upper.Cross(i >= 8 ? -forward : forward);
        axis = along(axis,upper.GetNormalizedPerpendicular());
        float bent = std::clamp(std::atan2(axis.Dot(upper.Cross(way)),upper.Dot(way)),0.f,2.24f);
        J::HingeConstraintSettings h;
        h.mPoint1 = h.mPoint2 = at;
        h.mHingeAxis1 = h.mHingeAxis2 = axis;
        h.mNormalAxis1 = h.mNormalAxis2 = along(axis.Cross(upper));
        h.mLimitsMin = -bent; h.mLimitsMax = 2.24f-bent; h.mMaxFrictionTorque = 1.2f;
        r.joint[i] = h.Create(a,b);
    } else {
        J::SwingTwistConstraintSettings s;
        s.mPosition1 = s.mPosition2 = at;
        s.mTwistAxis1 = s.mTwistAxis2 = way;
        s.mPlaneAxis1 = s.mPlaneAxis2 = along(way.Cross(forward),way.GetNormalizedPerpendicular());
        s.mNormalHalfConeAngle = i==1 ? .29f : i==2 ? .56f : i>=7 ? .71f : 1.22f;
        s.mPlaneHalfConeAngle = i>=7 ? .43f : s.mNormalHalfConeAngle;
        s.mTwistMaxAngle = i==1 ? .3f : i>=7 ? .35f : .65f;
        s.mTwistMinAngle = -s.mTwistMaxAngle;
        s.mMaxFrictionTorque = i==1 ? 5.f : 1.8f;
        r.joint[i] = s.Create(a,b);
    }
    sys.AddConstraint(r.joint[i]);
}
bool fall(Man& m,V velocity,V dir,const Blow& hit) {
    float c;
    std::unique_lock<std::mutex> lock;
    auto sys = cityphys::fallen(lock,c,clear);
    if (!sys) return false;
    auto& bi = sys->GetBodyInterfaceNoLock();
    const V centre(c,0,c);
    for (auto& r:rag) if (!r.man) {
        m.rig = int(&r-rag); r.man = &m;
        J::Ref<J::GroupFilterTable> filter = new J::GroupFilterTable(11);
        for (int i=1;i<11;++i) {
            filter->DisableCollision(i,link[i]);
            if (i==3 || i==5) filter->DisableCollision(i,0);
            if (i==7 || i==9) filter->DisableCollision(i,1);
        }
        V forward = Q::sRotation(V::sAxisY(),m.base.now.yaw)*V::sAxisZ();
        for (int i=0;i<11;++i) {
            auto s = segments[i];
            V a = (m.pose.p[s.j]-centre)/M, b = (end_of(m.pose,s)-centre)/M;
            Q q = Q::sFromTo(V::sAxisY(),along(b-a));
            float h = std::max(.006f,(b-a).Length()*.5f-s.radius*.52f);
            J::BodyCreationSettings set(new J::CapsuleShape(h,s.radius),(a+b)*.5f,q,J::EMotionType::Dynamic,3);
            set.mCollisionGroup = J::CollisionGroup(filter,m.id,i);
            set.mFriction = i>=3 && i<=6 ? .34f : i<=2 ? .48f : .75f; set.mAngularDamping = 1.25f; set.mGravityFactor = .84f;
            set.mOverrideMassProperties = J::EOverrideMassProperties::CalculateInertia;
            set.mMassPropertiesOverride.mMass = s.mass;
            set.mNumPositionStepsOverride = 7;
            set.mMaxAngularVelocity = 16;
            float push = hit.how == ByCar ? 4.3f : hit.how == Pellet ? 1.8f : .93f;
            set.mLinearVelocity = velocity+dir*(push*(i==0 ? .82f : i>=7 ? .34f : 1.26f)+(s.part==hit.part ? 1.9f : 0));
            if (hit.how==ByCar) set.mLinearVelocity += V(0,i>=7 ? 1.1f : 2.7f,0);
            if (s.j == m.cut && m.cut) set.mLinearVelocity += dir*2.4f+V(0,2,0);
            set.mMotionQuality = J::EMotionQuality::LinearCast;
            r.bone[i] = bi.CreateBody(set);
            if (!r.bone[i]) { drop(r,sys); return false; }
            bi.AddBody(r.bone[i]->GetID(),J::EActivation::Activate);
            if (i && s.j != m.cut) joint(r,i,a,forward,*sys);
        }
        for (int j=0;j<30;++j) {
            const auto* b = r.bone[owner[j]];
            Q inv = b->GetRotation().Conjugated();
            r.bind.p[j] = inv*((m.pose.p[j]-centre)/M-b->GetPosition());
            r.bind.q[j] = inv*m.pose.q[j];
        }
        return true;
    }
    return false;
}
bool read_back(Man& m,float dt) {
    float c;
    const V hips = m.pose.p[0];
    bool water = hips.GetY() < -1900 && cityphys::under(hips.GetX(),hips.GetY(),hips.GetZ()).matter == cityphys::WATER;
    std::unique_lock<std::mutex> lock;
    auto sys = cityphys::fallen(lock,c,clear);
    if (!sys || m.rig < 0) return true;
    Rag& r = rag[m.rig];
    float speed = 0;
    for (auto b:r.bone) {
        if (water && b->IsActive()) b->ApplyBuoyancyImpulse(V(0,tide::sea(hips.GetX(),hips.GetZ())/M,0),V::sAxisY(),1.12f,1.9f,1.8f,V::sZero(),sys->GetGravity(),dt);
        speed = std::max(speed,b->GetLinearVelocity().LengthSq()+.015f*b->GetAngularVelocity().LengthSq());
    }
    for (int j=0;j<30;++j) {
        const auto* b = r.bone[owner[j]];
        m.pose.p[j] = (b->GetPosition()+b->GetRotation()*r.bind.p[j])*M+V(c,0,c);
        m.pose.q[j] = b->GetRotation()*r.bind.q[j];
    }
    // A solver under load can leave the two anchors a few centimetres apart.
    // Close that gap on the skin and limit flexion even on the contact frame.
    for (int j:{8,16,23,27}) if (j!=m.cut) {
        int k=owner[j];
        V anchor=m.pose.p[j-1]+m.pose.q[j-1]*(m.start.q[j-1].Conjugated()*(m.start.p[j]-m.start.p[j-1]));
        V a=along(anchor-m.pose.p[j-1]), b=along(m.pose.p[j+1]-m.pose.p[j]);
        V shift=anchor-m.pose.p[j];
        int end=j;
        for (;end<30 && owner[end]==k;++end) m.pose.p[end]+=shift;
        if (a.Dot(b)<-.76604444f) {
            V bent=a*(-.76604444f)+along(b-a*a.Dot(b),a.GetNormalizedPerpendicular())*.64278761f;
            pivot(m.pose,j,end-1,Q::sFromTo(b,bent));
        }
    }
    r.quiet = speed < .018f ? r.quiet+dt : 0;
    if (r.quiet < .31f && m.age < (water ? 4.f : 6.f)) return false;
    drop(r,sys);
    return true;
}

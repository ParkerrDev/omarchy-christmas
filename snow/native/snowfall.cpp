#include "drift.h"
#include "atlas.h"
#include <QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGGeometryNode>
#include <QSGTextureMaterial>
#include <QSGSimpleTextureNode>
#include <QSGRendererInterface>
#include <QVariantMap>
#include <cstring>
#include <memory>

namespace snow {
using Sprite = QSGGeometry::TexturedPoint2D;

struct Surface {
    Bank bank;
    float x=0,y=0,w=0,h=0, vx=0,vy=0, ax=0,ay=0, radius=0, power=2, prevX=0,prevY=0;
    QString id;
    bool initialized=false, pinned=false;
    float bed(float u) const { return y+corner(u,w,radius,power); }
};
using Shelf=std::shared_ptr<Surface>;

// All simulation runs on the GUI thread. Scene graph nodes own only a
// snapshot of vertices, copied during Qt's synchronized render phase.
class Mesh : public QSGGeometryNode {
public:
    QSGGeometry data;
    int capacity=0;
    std::unique_ptr<QSGTexture> texture;
    explicit Mesh(QQuickWindow *window) :
        data(QSGGeometry::defaultAttributes_TexturedPoint2D(),0) {
        data.setDrawingMode(QSGGeometry::DrawTriangles);
        data.setVertexDataPattern(QSGGeometry::StreamPattern);
        setGeometry(&data);
        {
            texture.reset(window->createTextureFromImage(atlas(),QQuickWindow::TextureHasMipmaps));
            if (!texture) return;
            auto *m=new QSGTextureMaterial;
            m->setTexture(texture.get());
            m->setFiltering(QSGTexture::Linear);
            m->setMipmapFiltering(QSGTexture::Linear);
            setMaterial(m);
        }
        setFlag(OwnsMaterial);
    }
    template<class T> void upload(const std::vector<T> &v) {
        if (int(v.size())>capacity) {
            capacity=int(v.size())+1024;
            data.allocate(capacity);
        }
        data.setVertexCount(int(v.size()));
        if (!v.empty()) std::memcpy(data.vertexData(),v.data(),v.size()*sizeof(T));
        data.markVertexDataDirty();
        markDirty(DirtyGeometry);
    }
};
struct Patch {
    Drift drift;
    float x,y;
    bool ground;
};

struct Scene : QSGNode {
    Mesh *flakes;
    struct Layer {
        QSGSimpleTextureNode *node=nullptr;
        Drift last;
        Strip strip;
        int above=0, height=0;
    };
    std::vector<Layer> banks;
    explicit Scene(QQuickWindow *window) : flakes(new Mesh(window)) {
        if (flakes->texture) appendChildNode(flakes);
        else { delete flakes; flakes=nullptr; }
    }
    void uploadBanks(QQuickWindow *window,const std::vector<Patch> &patches) {
        while (banks.size()>patches.size()) {
            delete banks.back().node;
            banks.pop_back();
        }
        banks.resize(patches.size());
        for (size_t i=0;i<patches.size();++i) {
            auto &layer=banks[i];
            const auto &patch=patches[i];
            if (layer.last!=patch.drift) {
                auto &strip=layer.strip;
                strip.paint(patch.drift,patch.ground,&layer.last);
                if (strip.rgba.empty()) continue;
                QImage image(strip.w,strip.h,QImage::Format_ARGB32_Premultiplied);
                if (image.isNull()) continue;
                std::memcpy(image.bits(),strip.rgba.data(),strip.rgba.size()*4);
                auto texture=window->createTextureFromImage(image);
                if (!texture) continue;
                if (!layer.node) {
                    layer.node=new QSGSimpleTextureNode;
                    layer.node->setOwnsTexture(true);
                    layer.node->setFiltering(QSGTexture::Linear);
                    insertChildNodeBefore(layer.node,flakes);
                }
                layer.node->setTexture(texture);
                layer.last=patch.drift;
                layer.above=strip.above;
                layer.height=strip.h/2;
            }
            if (layer.node) layer.node->setRect(patch.x,patch.y-layer.above,patch.drift.width,layer.height);
        }
    }
};

class SnowField : public QQuickItem {
    Q_OBJECT
    Random rng;
    std::vector<Grain> grains, debris;
    std::vector<Sprite> sprites;
    std::vector<Patch> crust;
    std::vector<Shelf> ledges;
    Surface ground;
    // Keep sleeping ledges across workspace changes, with a shared upper
    // bound. Active shelves remain owned by the outputs that display them.
    size_t pixelsLeft=bankPixels;
    inline static QHash<QString,Shelf> cache;
    float W=0,H=0,elapsed=0,density=.5f,wind=.3f,scale=1,fall=1,catchRate=.35f;
    float cap=14, floorCap=14, pileSpeed=1, pointerForce=.6f;
    float px=-10000,py=-10000,pvx=0,pvy=0;
    float slideAge=1, duration=0, direction=1;
    bool vertical=false, piles=true, shed=true, far=true, crystal=true, near=true;
    QVector4D curve{.05f,.9f,.1f,1};
    QString workspace;
    inline static int instances=0;
    struct Outgoing { Surface state; float x,y; };
    std::vector<Outgoing> leaving;
    double lastSample=0, lastBankTime=-1;
    bool bankDirty=true, uploadBank=true;
    struct Box { float x,y,w,h; };
    struct Target { Shelf shelf; Box rect; };
    std::vector<Target> targets;

    Grain spawn(bool fill,int layer=-1) {
        if (layer<0) {
            float choice=rng.unit()*(1+(far?1.24f:0)+(crystal?.066f:0)+(near?.064f:0));
            layer=choice<1 ? 1 : choice<1+(far?1.24f:0) ? 0 :
                         choice<1+(far?1.24f:0)+(crystal?.066f:0) ? 2 : 3;
        }
        // Keep the same depth on respawn. Otherwise slow distant flakes
        // gradually crowd out all of the faster foreground snow.
        float u=rng.unit();
        constexpr float size[]={1.55f,2.2f,7.f,9.f};
        constexpr float spread[]={1.6f,4.6f,8.8f,14.f};
        constexpr float speed[]={33,57,49,103};
        float r=(size[layer]+u*u*spread[layer])*scale;
        float vt=speed[layer]*(.84f+.57f*u+.27f*rng.unit())*fall;
        int tile=layer*8+int(rng.unit()*(layer==3 ? 4 : 8));
        float amount=layer==0 || layer==3 ? 0.f : (4+u*u*16)*pileSpeed;
        return {rng.range(0,W), fill?rng.range(-20,H):-r-2,wind*36,vt,r,
                rng.range(0,6.28f),rng.range(-2.25f,2.25f),rng.range(-3.14f,3.14f),
                vt,amount,tile,amount>0 && rng.unit()<catchRate,rng.range(-1.4f,1.4f)};
    }

    void spill(float x,float y,float mass,float vx,float vy) {
        if (mass<.02f || !shed || debris.size()>=320 || y>=H) return;
        debris.push_back({x,y,vx+rng.range(-24,24),vy-rng.range(8,46),
            clamp(std::sqrt(mass)*.68f,1.3f,10.f),0,rng.range(-6,6),0,
            rng.range(220,420),mass,28+int(rng.unit()*4),true});
    }

    // Detach packed snow as scattered aggregates. Sample entire width
    // even for a monitor-wide ledge instead of exhausting the pool at left.
    void flurry(const Surface &s,float u,float m,float vx,float vy) {
        float chance=std::min(1.f,72.f/std::max(1,s.bank.count()));
        if (m<.05f || rng.unit()>chance) return;
        spill(s.x+u,s.bed(u),m/chance,clamp(vx,-320.f,320.f),clamp(vy,-220.f,220.f));
    }

    void move(Surface &s,Box r,float dt,bool reset) {
        float dx=r.x-s.x,dy=r.y-s.y;
        bool resize=r.w!=s.w;
        auto loose=[&](float u,float m){ if (!reset) flurry(s,u,m,s.vx,s.vy); };
        if (resize) s.bank.resize(r.w,-dx,loose);
        float dxCenter=resize ? 0 : dx;
        if (r.h!=s.h) dy=0;
        if (reset || std::abs(dxCenter)+std::abs(dy)>480) {
            s.vx=s.vy=s.ax=s.ay=s.bank.speed=0;
        } else {
            float k=1-std::exp(-dt*18);
            float dvx=(dxCenter/dt-s.vx)*k, dvy=(dy/dt-s.vy)*k;
            s.vx+=dvx; s.vy+=dvy;
            s.ax=clamp(dvx/dt,-5000.f,5000.f);
            s.ay=clamp(dvy/dt,-5000.f,5000.f);
        }
        s.prevX=reset?r.x:s.x; s.prevY=reset?r.y:s.y;
        s.x=r.x; s.y=r.y; s.w=r.w; s.h=r.h;
        s.initialized=true;
    }

    float transition() const {
        if (slideAge>=duration || duration<=0) return 1;
        float t=slideAge/duration,lo=0,hi=1;
        auto cubic=[](float u,float p,float q) {
            float v=1-u;
            return 3*v*u*(v*p+u*q)+u*u*u;
        };
        for (int i=0;i<10;++i) {
            float mid=(lo+hi)*.5f;
            if (cubic(mid,curve.x(),curve.z())<t) lo=mid; else hi=mid;
        }
        return cubic((lo+hi)*.5f,curve.y(),curve.w());
    }

    void updateSurfaces(float dt,int left) {
        bankDirty |= slideAge<duration;
        slideAge+=dt;
        float travel=transition()*direction;
        if (slideAge>=duration) leaving.clear();
        for (auto &old:leaving) {
            auto &s=old.state;
            if (vertical) s.y=old.y-travel; else s.x=old.x-travel;
        }
        for (auto &target:targets) {
            auto &s=*target.shelf;
            auto r=target.rect;
            if (left>1 && s.initialized && slideAge>=duration) {
                r.x=s.x+(r.x-s.x)/left; r.y=s.y+(r.y-s.y)/left;
                r.w=s.w+(r.w-s.w)/left; r.h=s.h+(r.h-s.h)/left;
            }
            bool switching=slideAge<duration && !s.pinned;
            if (switching) {
                if (vertical) r.y+=direction-travel; else r.x+=direction-travel;
            }
            move(s,r,dt,!s.initialized || switching || slideAge-dt<duration);
            if (!piles) continue;
            bankDirty |= std::abs(s.bank.speed)>1 || std::abs(s.ax)+std::abs(s.ay)>50;
            s.bank.evolve(dt,shed?s.ax:0,shed?s.ay:0,cap,[&](float u,float m){
                flurry(s,u,m,s.vx+s.bank.speed,s.vy);
            });
        }
        if (piles) ground.bank.evolve(dt,0,0,floorCap,[](float,float){});
    }

    bool occluded(float x,float y,int before) const {
        for (int i=0;i<before;++i) {
            auto &s=*ledges[i];
            if (x<s.x || x>s.x+s.w || y<s.y || y>s.y+s.h) continue;
            float dy=corner(x-s.x,s.w,s.radius,s.power);
            if (y>=s.y+dy && y<=s.y+s.h-dy) return true;
        }
        return false;
    }

    float exposedDepth(const Surface &s,float u) const {
        float y=s.bed(u), x=s.x+u;
        float d=s.bank.depth(u);
        d*=std::sqrt(clamp(std::min(u,s.w-u)/std::max(4.f,s.radius),0.f,1.f));
        d=std::min(d,std::max(0.f,y));
        for (const auto &other:ledges) {
            if (other.get()==&s || x<other->x || x>other->x+other->w) continue;
            float bottom=other->y+other->h-corner(x-other->x,other->w,other->radius,other->power);
            if (bottom<=y) d=std::min(d,y-bottom);
        }
        return d;
    }

    // Intersect the swept segment with each exposed top, including its
    // current pile. A particle cannot land again after passing below it.
    bool hit(Grain &g,float oldX,float oldY) {
        float bottom=g.y+g.radius*.55f, start=oldY+g.radius*.55f;
        if (bottom<=start && ledges.empty()) return false;
        float stop=ground.y-(piles?ground.bank.depth(g.x):0);
        Surface *bed=&ground;
        float contact=g.x;
        if (g.catches && slideAge>=duration) {
            for (int i=0;i<int(ledges.size());++i) {
                auto &s=*ledges[i];
                if (bottom<s.y-cap || start>s.prevY+s.radius) continue;
                float dy=bottom-start-(s.y-s.prevY);
                if (dy<=0) continue;
                float t=clamp((s.prevY-start)/dy,0.f,1.f);
                float u=std::lerp(oldX-s.prevX,g.x-s.x,t);
                if (u<0 || u>=s.w) continue;
                float y=s.bed(u)-(piles?exposedDepth(s,u):0);
                if (start>s.prevY+y-s.y || y>bottom || y>=stop || occluded(s.x+u,y,i)) continue;
                if (std::min(u,s.w-u)<s.radius*.32f) continue;
                stop=y; bed=&s; contact=s.x+u;
            }
        }
        if (bottom<stop) return false;
        if (piles && g.mass>0) {
            float rest=bed->bank.deposit(contact-bed->x,g.mass,bed==&ground?floorCap:cap);
            if (bed!=&ground && rest>.05f) {
                // Excess tumbles over the front of the ledge.
                g.radius*=std::sqrt(rest/g.mass);
                g.mass=rest;
                g.vx*=.55f;
                g.vy*=.32f;
                g.spin=-g.spin;
                return false;
            }
        }
        return true;
    }

    void sprite(const Grain &g) {
        float r=g.radius;
        if (g.y < -r || g.y>H+r || g.x < -r || g.x>W+r) return;
        if (g.tile<8 && occluded(g.x,g.y,int(ledges.size()))) return;
        float c=1,s=0,aspect=1;
        if (g.tile>=8) {
            c=std::cos(g.angle); s=std::sin(g.angle);
            aspect=g.area;
        }
        float u=(g.tile%8)*.125f,v=(g.tile/8)*.25f;
        auto point=[&](float x,float y) {
            Sprite p;
            p.set(g.x+r*(c*x-s*y*aspect),g.y+r*(s*x+c*y*aspect),
                  u+.0625f+x*.061f,v+.125f+y*.122f);
            return p;
        };
        auto a=point(-1,-1),b=point(1,-1),d=point(-1,1),e=point(1,1);
        sprites.insert(sprites.end(),{a,b,d,d,b,e});
    }

    void drawBank(const Surface &s,int index) {
        if (!piles) return;
        if (s.y< -s.radius || s.y>H+cap || s.x>W || s.x+s.w<0) return;
        bool floor=&s==&ground;
        Drift drift{s.w,s.radius,s.power,s.bank.seed,{}};
        drift.profile.reserve(s.bank.count());
        uint16_t peak=0;
        for (int i=0;i<s.bank.count();++i) {
            float u=std::min(s.w,(i+.5f)*pitch);
            float d=floor?s.bank.height(i):exposedDepth(s,u);
            if (!floor && occluded(s.x+u,s.bed(u)-d*.5f,index)) d=0;
            auto level=uint16_t(clamp(d*8+.5f,0.f,640.f));
            drift.profile.push_back(level);
            peak=std::max(peak,level);
        }
        if (peak && reserveStrip(pixelsLeft,s.w,peak,floor)) crust.push_back({std::move(drift),s.x,s.y,floor});
    }

    void simulate(float dt,int left) {
        updateSurfaces(dt,left);
        float breeze=wind*(34+48*std::sin(elapsed*.21f)+18*std::sin(elapsed*.064f+1.3f)+12*std::sin(elapsed*.53f));
        auto fly=[&](Grain &g,bool loose) {
            float x=g.x,y=g.y;
            float shear=std::sin(y*.007f+elapsed*.74f)+std::sin(x*.005f-elapsed*.42f);
            float depth=g.tile<8 ? .45f : g.tile<24 ? 1 : 1.4f;
            g.advance(dt,(breeze+shear*(wind*38+7))*depth,shear*8,px,py,pvx,pvy,
                      g.tile<8 ? 0 : pointerForce);
            if (!loose) {
                float margin=std::max(20.f,g.radius);
                if (g.x < -margin) g.x+=W+2*margin;
                else if (g.x>W+margin) g.x-=W+2*margin;
                if (std::abs(g.x-x)>W*.5f) x=g.x;
            }
            return g.y>H+24 || (loose && (g.x<0 || g.x>W)) ||
                   ((loose || (g.tile>=8 && g.tile<24)) && hit(g,x,y));
        };
        for (auto &g:grains) if (fly(g,false)) g=spawn(false,g.tile/8);
        std::erase_if(debris,[&](Grain &g){ return fly(g,true); });
    }

public:
    SnowField() {
        ++instances;
        setFlag(ItemHasContents);
        rng.state^=quintptr(this)>>5;
        debris.reserve(320);
    }
    ~SnowField() override {
        if (--instances == 0) cache.clear();
    }

    Q_INVOKABLE void configure(const QVariantMap &cfg) {
        auto number=[&](const char *key,float lo,float hi) {
            return clamp(cfg.value(key).toFloat(),lo,hi);
        };
        density=number("density",0,1.5f);
        wind=number("wind",0,1.5f)*(cfg.value("windDirection").toFloat()<0?-1:1);
        scale=number("flakeSize",.4f,2.5f);
        fall=number("fallSpeed",.2f,3);
        cap=number("windowPileMax",0,80);
        floorCap=number("groundPileMax",0,80);
        catchRate=number("landOnWindows",0,1);
        pileSpeed=number("pileSpeed",0,25);
        pointerForce=cfg.value("cursor").toBool()?number("cursorStrength",0,1):0;
        far=cfg.value("behindWindows").toBool();
        crystal=cfg.value("crystals").toBool();
        near=cfg.value("nearFlakes").toBool();
        piles=cfg.value("piles").toBool();
        shed=cfg.value("dropOnMove").toBool();
        grains.clear();
        bankDirty=true;
    }

    Q_INVOKABLE void sync(const QVariantList &list,QString ws,float seconds,
                          QVector4D bezier,bool vert) {
        bankDirty=true;
        bool change=!workspace.isEmpty() && ws!=workspace;
        if (change) {
            leaving.clear();
            duration=seconds;
            slideAge=0;
            curve=bezier;
            vertical=vert;
            direction=(ws.toInt()>workspace.toInt()?1:-1)*(vertical?H:W);
            if (seconds>0) for (auto &s:ledges) if (!s->pinned) {
                if (leaving.size()>=maxLeaving) break;
                leaving.push_back({*s,s->x,s->y});
            }
        }
        workspace=ws;
        targets.clear();
        std::vector<Shelf> next;
        for (auto &value:list) {
            if (next.size()>=maxActive) break;
            auto r=value.toMap();
            auto id=r.value("addr").toString();
            if (id.isEmpty() || id.size()>32) continue;
            auto ptr=cache.value(id);
            if (!ptr) {
                if (size_t(cache.size())>=maxCached) {
                    auto old=cache.begin();
                    while (old!=cache.end() && old.value().use_count()>1) ++old;
                    if (old!=cache.end()) cache.erase(old);
                }
                ptr=std::make_shared<Surface>();
                if (size_t(cache.size())<maxCached) cache.insert(id,ptr);
            }
            auto &s=*ptr;
            s.id=id;
            s.pinned=r.value("pinned").toBool();
            if (std::find(ledges.begin(),ledges.end(),ptr)==ledges.end()) s.initialized=false;
            s.radius=clamp(r.value("radius").toFloat(),0.f,128.f);
            s.power=clamp(r.value("power").toFloat(),1.f,10.f);
            s.bank.seed=uint32_t(id.toULongLong(nullptr,16));
            targets.push_back({ptr,{r["x"].toFloat(),r["y"].toFloat(),r["w"].toFloat(),r["h"].toFloat()}});
            next.push_back(ptr);
        }
        ledges.swap(next);
    }

    Q_INVOKABLE void closed(const QString &id) {
        for (auto &p:ledges) if (p->id==id && shed && piles) {
            auto &s=*p;
            for (int i=0;i<s.bank.count();++i)
                flurry(s,(i+.5f)*pitch,s.bank.mass[i],s.vx,s.vy);
        }
        std::erase_if(targets,[&](auto &v){return v.shelf->id==id;});
        std::erase_if(ledges,[&](auto &v){return v->id==id;});
        cache.remove(id);
        bankDirty=true;
    }

    Q_INVOKABLE void advance(double t, QVector4D cursor) {
        bankDirty |= W!=width() || H!=height();
        W=width(); H=height();
        if (W<2 || H<2) return;
        ground.w=W; ground.y=H;
        ground.bank.resize(W,0,[](float,float){});
        px=cursor.x(); py=cursor.y(); pvx=cursor.z(); pvy=cursor.w();
        float dt=lastSample>0 ? clamp(float(t-lastSample),.001f,.1f) : 1/30.f;
        lastSample=t;
        int count=std::min(5000,int(W*H*density*(.00033f+(far?.00034f:0)) / std::max(1.f,scale)));
        if (int(grains.size())>count) grains.resize(count);
        while (int(grains.size())<count) grains.push_back(spawn(true));
        int n=clamp(int(std::ceil(dt*30-.05f)),1,3);
        for (int i=0;i<n;++i) {
            elapsed+=dt/n;
            simulate(dt/n,n-i);
        }
        sprites.clear();
        // Slowly accumulating snow can reuse the previous textures.
        if (bankDirty || (piles && t-lastBankTime>=.25)) {
            crust.clear();
            pixelsLeft=bankPixels;
            if (piles) {
                drawBank(ground,0);
                for (const auto &old:leaving) drawBank(old.state,0);
                for (int i=int(ledges.size())-1;i>=0;--i) drawBank(*ledges[i],i);
            }
            lastBankTime=t;
            bankDirty=false;
            uploadBank=true;
        }
        for (const auto &g:grains) sprite(g);
        for (const auto &g:debris) sprite(g);
        update();
    }
signals:
    void failed();
protected:
    QSGNode *updatePaintNode(QSGNode *node,UpdatePaintNodeData *) override {
        if (window()->rendererInterface()->graphicsApi()==QSGRendererInterface::Software) {
            QMetaObject::invokeMethod(this, &SnowField::failed, Qt::QueuedConnection);
            return nullptr;
        }
        if (!node && sprites.empty() && crust.empty()) return nullptr;
        auto scene=node?static_cast<Scene *>(node):new Scene(window());
        if (!scene->flakes) {
            delete scene;
            QMetaObject::invokeMethod(this, &SnowField::failed, Qt::QueuedConnection);
            return nullptr;
        }
        scene->flakes->upload(sprites);
        if (!node || uploadBank) scene->uploadBanks(window(),crust);
        uploadBank=false;
        return scene;
    }
};
}

class SnowPlugin : public QQmlExtensionPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)
public:
    void registerTypes(const char *uri) override {
        qmlRegisterType<snow::SnowField>(uri,1,0,"SnowField");
    }
};
#include "snowfall.moc"

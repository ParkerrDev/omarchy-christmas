#pragma once
#include "physics.h"
#include <QImage>
#include <QPainter>
#include <QRadialGradient>

namespace snow {
// Each source tile has a transparent gutter for minification. Real snow
// is mostly irregular aggregates. Only a few plates face the viewer.
inline const QImage &atlas() {
    static const QImage image=[] {
        QImage out(1024,512,QImage::Format_ARGB32_Premultiplied);
        out.fill(Qt::transparent);
        QPainter p(&out);
        p.setRenderHint(QPainter::Antialiasing);
        for (int i=0;i<32;++i) {
            p.save();
            p.translate(64+128*(i%8),64+128*(i/8));
            Random rng{uint32_t(49157*(i+11))};
            auto haze=[&](float x,float y,float r,int alpha) {
                QRadialGradient wash(x,y,r);
                wash.setColorAt(0,QColor(251,254,255,alpha));
                wash.setColorAt(.34,QColor(231,243,255,alpha*73/100));
                wash.setColorAt(.73,QColor(211,231,252,alpha*17/100));
                wash.setColorAt(1,QColor(198,222,255,0));
                p.setPen(Qt::NoPen); p.setBrush(wash);
                p.drawEllipse(QPointF(x,y),r,r);
            };
            if (i<8 || (i>=24 && i<28)) {
                bool far=i<8;
                haze(0,0,58,far?60+i*11:37+7*(i%4));
                haze(-5,-3,far?32:41,far?80:24);
            } else if (i<16 || i>=28) {
                haze(0,0,59,78);
                for (int j=0;j<5;++j) {
                    float a=2.4f*j, x=std::cos(a)*j*6,y=std::sin(a)*j*6;
                    haze(x,y,rng.range(18,36),135);
                    for (int k=0;k<12;++k) {
                        float r=rng.range(2,8);
                        p.setBrush(QColor(221+k*3,238+k,255,int(rng.range(75,225))));
                        p.drawEllipse(QPointF(x+rng.range(-14,14),y+rng.range(-14,14)),r,r*.76);
                    }
                }
            } else {
                haze(0,0,59,46);
                int variant=i-16;
                float thickness=variant%3==0?4.6f:3.2f;
                for (int arm=0;arm<6;++arm) {
                    p.rotate(60);
                    auto branch=[&](float x,float y,float u,float w,float size) {
                        p.setPen(QPen(QColor(221+arm*6,239+arm*3,255,228),size,Qt::SolidLine,Qt::RoundCap));
                        p.drawLine(QLineF(x,y,u,w));
                    };
                    branch(0,0,51+rng.range(-2,2),0,thickness);
                    branch(10,0,5,8.66f,2.4f);
                    branch(10,0,5,-8.66f,2.4f);
                    for (int side : {-1,1}) {
                        for (int k=0;k<5;++k) {
                            float at=11+7.7f*k+(variant%2)*3;
                            float len=(25-3.9f*k)*(.56f+.5f*hash(variant*31+k))+rng.range(-1,1);
                            float x=at+len*.5f, y=side*len*.866f;
                            branch(at,0,x,y,thickness*.86f);
                            if (len>12) {
                                branch(at+len*.27f,y*.54f,at+len*.75f,y*.54f,2.1f);
                                branch(at+len*.34f,y*.68f,at+len*.17f,y,1.8f);
                            }
                            if (variant%3==1) branch(x,y,x+5,y,2);
                        }
                    }
                }
            }
            p.restore();
        }
        p.end();
        return out;
    }();
    return image;
}
}

import sys,os
os.environ['QT_QPA_PLATFORM']='offscreen'
from PySide6.QtWidgets import *; from PySide6.QtGui import *; from PySide6.QtCore import *
app=QApplication([])
class WPushButton(QPushButton): pass
class Rec(QWidget):
    def __init__(s,st,sec,vu,lit=True): super().__init__(); s.a=(st,sec,vu,lit); s.setFixedSize(240,24)
    def paintEvent(s,e):
        st,sec,vu,lit=s.a; W=66;p=QPainter(s);p.setRenderHint(QPainter.Antialiasing);C=QColor;w=st==1;r=st>=2;lit=r or(w and lit)
        b=QRectF(.5,.5,W-1,s.height()-1);p.setPen(QPen(C('#ff4d4d') if r or w else C('#2f3036'),1));p.setBrush(C('#d92f2f') if r else C('#5a2226') if lit else C('#26272c'));p.drawRoundedRect(b,5,5)
        f=s.font();f.setPixelSize(10);f.setBold(True);p.setFont(f);tw=p.fontMetrics().horizontalAdvance('REC');l=b.center().x()-(tw+14)/2;ink=C('#fff') if r else C('#ff6b6b' if lit else '#a4555a') if w else C('#e9eaee')
        p.setPen(Qt.NoPen);p.setBrush(C('#fff') if r else ink if w else C('#8b8e97'));p.drawEllipse(QPointF(l+4,b.center().y()),4,4);p.setPen(ink);p.drawText(QRectF(l+14,b.top(),tw+4,b.height()),Qt.AlignLeft|Qt.AlignVCenter,'REC')
        f.setPixelSize(12);f.setBold(False);p.setFont(f);p.setPen(C('#e9eaee') if r else C('#8b8e97'));p.drawText(QRectF(W,0,62,s.height()),Qt.AlignCenter,'%02d:%02d'%(sec//60,sec%60))
        v=QRectF(W+64,8,s.width()-W-64,8);p.setPen(Qt.NoPen);p.setBrush(C('#2a2b30'));p.drawRoundedRect(v,2,2);g=QLinearGradient(v.topLeft(),v.topRight())
        for a,c in((0,'#33d14a'),(.65,'#33d14a'),(.82,'#e8d317'),(1,'#ff4d4d')): g.setColorAt(a,C(c))
        p.setBrush(g);p.drawRoundedRect(QRectF(v.left(),v.top(),v.width()*vu,8),2,2)
class Lim(QWidget):
    def __init__(s): super().__init__(); s.setFixedSize(78,24)
    def paintEvent(s,e):
        p=QPainter(s);p.setRenderHint(QPainter.Antialiasing);r=QRectF(s.rect()).adjusted(.5,.5,-.5,-.5);p.setPen(QPen(QColor('#2f3036'),1));p.setBrush(QColor('#26272c'));p.drawRoundedRect(r,5,5);f=s.font();f.setPixelSize(10);f.setBold(True);p.setFont(f);p.setPen(QColor('#c9ccd3'));p.drawText(r,Qt.AlignCenter,'LIMIT 0')
R='/home/claude/ddj1000-box/res/skins/MonDJ/'
Q=open(R+'style.qss').read().replace('WPushButton','QPushButton')+'''
*{font-family:Inter} #HelpBtn{font-size:12px;font-weight:700;border:1px solid #2f3036;border-radius:5px;color:#8b8e97;background-color:#26272c}
#HelpBtn[on="1"]{color:#ffffff;background-color:#2f6bff;border-color:#2f6bff}'''
def L(t,n,w,h=24):
    l=QLabel(t);l.setObjectName(n);l.setFixedSize(w,h);return l
def B(t,n,w):
    b=QPushButton(t);b.setObjectName(n);b.setFixedSize(w,24);return b
class Cpu(QWidget):
    def __init__(s): super().__init__();s.setFixedSize(90,8)
    def paintEvent(s,e):
        p=QPainter(s);p.fillRect(s.rect(),QColor('#2a2b30'));p.fillRect(0,0,22,8,QColor('#33d14a'))
def bar(on):
    w=QWidget();w.setObjectName('TopBar');w.setAttribute(Qt.WA_StyledBackground);w.setFixedSize(1920,34);h=QHBoxLayout(w);h.setContentsMargins(14,0,14,0);h.setSpacing(0)
    z=L('ZOOM','ZoomLbl',44);z.setAlignment(Qt.AlignCenter);h.addWidget(z)
    for t in('−','+','↺'): h.addWidget(B(t,'ZoomBtn',30))
    h.addSpacing(96);h.addWidget(B('2 DECKS','ViewBtn',80));h.addSpacing(174);h.addStretch()
    a=L('DDJ-1000BOX','AppTitle',170);a.setAlignment(Qt.AlignRight|Qt.AlignVCenter);b=L('PRO','AppPro',64);b.setAlignment(Qt.AlignLeft|Qt.AlignVCenter);h.addWidget(a);h.addWidget(b);h.addStretch()
    h.addWidget(Rec(0,0,.55));h.addSpacing(22);h.addWidget(Lim());h.addSpacing(12);c=L('CPU','CpuLbl',30);h.addWidget(c);h.addWidget(Cpu());h.addSpacing(14)
    q=B('?','HelpBtn',24);q.setProperty('on','1' if on else '0');h.addWidget(q);return w
T=QWidget();T.setStyleSheet(Q)
bars=[bar(0),bar(1)]
for b in bars: b.setParent(T)
T.resize(1920,34);bars[0].show();T.setAttribute(Qt.WA_DontShowOnScreen);T.show();app.processEvents()
def shot(b,s=1):
    im=QImage(int(b.width()*s),int(b.height()*s),QImage.Format_ARGB32);im.setDevicePixelRatio(s);im.fill(QColor('#1b1c20'));b.render(im);return im
bars[1].show();app.processEvents()
W=QImage(1920,640,QImage.Format_ARGB32);W.fill(QColor('#0e0e10'));p=QPainter(W);p.setRenderHint(QPainter.Antialiasing)
def tx(x,y,t,px,b=0,c='#e9eaee'):
    f=QFont('Inter');f.setPixelSize(px);f.setBold(bool(b));p.setFont(f);p.setPen(QColor(c));p.drawText(x,y,t)
tx(30,46,'La barre du haut, grandeur réelle',22,1);p.drawImage(0,70,shot(bars[0]))
tx(30,164,'Le coin droit, agrandi',22,1)
for i,(b,t,d) in enumerate(((bars[0],'Éteint','Gris. Aucune bulle ne dérange pendant un mix.'),(bars[1],'Allumé','Bleu. Une bulle explique le bouton sous la souris.'))):
    x=30+i*945;p.setPen(QPen(QColor('#26272c'),1));p.setBrush(QColor('#17181b'));p.drawRoundedRect(QRectF(x,185,915,425),12,12)
    im=shot(b,3.4);r=QRect(int(im.width()-862),0,862,im.height());p.drawImage(QPoint(x+26,208),im.copy(r) if 0 else im,QRect(r)) if 0 else None
    c=im.copy(r);c.setDevicePixelRatio(1);p.drawImage(x+26,208,c)
    tx(x+30,370,t,24,1);tx(x+30,404,d,20,0,'#a4a7b0')
    if i:
        p.setPen(QPen(QColor('#3a3b42'),1.5));p.setBrush(QColor('#1d1e23'));p.drawRoundedRect(QRectF(x+30,440,560,130),8,8)
        tx(x+52,478,'LIMIT',20,1);tx(x+52,512,'Empêche le son de saturer à la sortie MASTER.',19,0,'#c9ccd3');tx(x+52,544,'Le chiffre montre de combien il baisse.',19,0,'#c9ccd3')
        tx(x+612,512,'(exemple de bulle)',18,0,'#8b8e97')
p.end();W.save('/mnt/user-data/outputs/bouton-aide-apercu.png')

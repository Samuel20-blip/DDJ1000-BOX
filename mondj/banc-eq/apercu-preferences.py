import os,sys,glob
os.environ['QT_QPA_PLATFORM']='offscreen'
from PySide6.QtWidgets import *; from PySide6.QtCore import *; from PySide6.QtGui import *; from PySide6.QtUiTools import QUiLoader
exec(open('/tmp/t/py/eqdlg.py').read().split("app=QApplication")[0].split('\n',4)[4]) if 0 else None
R='/home/claude/ddj1000-box/';app=QApplication([]);app.setStyle('Windows');app.setFont(QFont('Inter',9))
q=open(R+'res/mondj/preferences.qss').read().replace(':/mondj/',R+'res/mondj/')
tr={}
import xml.etree.ElementTree as ET
for c in ET.parse(R+'res/translations/mixxx_fr.ts').getroot().iter('context'):
    for m in c.iter('message'):
        t=m.findtext('translation'); 
        if t: tr[(c.findtext('name'),m.findtext('source'))]=t
def trad(w,ctx):
    for x in [w]+w.findChildren(QWidget):
        for g,s in(('text','setText'),('title','setTitle')):
            if hasattr(x,g) and hasattr(x,s):
                v=getattr(x,g)(); t=tr.get((ctx,v)); 
                if t: getattr(x,s)(t)
class L(QUiLoader):
    def createWidget(self,c,p=None,n=''):
        return super().createWidget({'WCollapsibleGroupBox':'QGroupBox'}.get(c,c),p,n)
P=QPalette()
for r,c in((QPalette.Window,'#141417'),(QPalette.WindowText,'#e9eaee'),(QPalette.Base,'#17181b'),(QPalette.AlternateBase,'#1b1c20'),(QPalette.Text,'#e9eaee'),(QPalette.Button,'#26272c'),(QPalette.ButtonText,'#e9eaee'),(QPalette.Highlight,'#2f6bff'),(QPalette.HighlightedText,'#ffffff'),(QPalette.Link,'#7ea6ff')): P.setColor(r,QColor(c))
pages=[('Matériel audio','sound'),('Bibliothèque','library'),('Interface','interface'),('Formes d\'onde','waveform'),('Platines','deck'),('Table de mixage','mixer'),('Couleurs','colors'),('Effets','effects'),('Auto DJ','autodj'),('Diffusion','broadcast'),('Enregistrement','record'),('Détection de battement','beats'),('Détection de tonalité','key'),('Normalisation','replaygain')]
ic={'sound':'soundhardware','library':'library','interface':'interface','waveform':'waveforms','deck':'decks','mixer':'crossfader','colors':'colors','effects':'effects','autodj':'autodj','broadcast':'broadcast','record':'recording','beats':'bpmdetect','key':'keydetect','replaygain':'replaygain'}
def page(nom,fait=None,size=(1230,784)):
    d=L().load(R+'src/preferences/dialog/dlgpreferencesdlg.ui');d.setPalette(P);d.setStyleSheet(q)
    t=d.findChild(QTreeWidget,'contentsTreeWidget');t.setHeaderHidden(True);t.setIconSize(QSize(32,32) if 0 else QSize(24,24))
    st=d.findChild(QStackedWidget,'pagesWidget')
    for lab,n in pages:
        i=QTreeWidgetItem(t,[lab]);f=R+'res/images/preferences/light/ic_preferences_%s.svg'%ic[n]
        if os.path.exists(f): i.setIcon(0,QIcon(f))
        if n==nom:
            t.setCurrentItem(i);w=L().load(R+'src/preferences/dialog/dlgpref%sdlg.ui'%n);trad(w,w.objectName())
            if fait: fait(w)
            s=QScrollArea();s.setWidgetResizable(True);s.setWidget(w);st.addWidget(s);st.setCurrentWidget(s)
    d.findChild(QSplitter,'splitter').setSizes([190,1030]);d.resize(*size);d.setAttribute(Qt.WA_DontShowOnScreen);d.show();app.processEvents()
    if fait:
        g=w.findChild(QGroupBox,'MainMainEQ');s.ensureWidgetVisible(g);s.verticalScrollBar().setValue(s.verticalScrollBar().maximum());app.processEvents()
    im=QImage(d.size(),QImage.Format_ARGB32);d.render(im);return im
def eq(w):
    G=[-3,-2,0,1.5,3,2.5,1,-1,-3,-4.5,-4,-2.5,-1,0,0,0,0,0,0,0,-1.5,-3,-2.5,-1,0,0,.5,1,1.5,1,0]
    F=[20,25,31.5,40,50,63,80,100,125,160,200,250,315,400,500,630,800,1000,1250,1600,2000,2500,3150,4000,5000,6300,8000,10000,12500,16000,20000]
    w.findChild(QComboBox,'comboBoxMainEq').addItems(['Égaliseur 31 bandes']);w.findChild(QPushButton,'pbResetMainEq').setText('Remettre à plat')
    g=w.findChild(QGridLayout,'slidersGridLayout');g.setHorizontalSpacing(1);f=QFont('Inter');f.setPixelSize(10)
    for i,(z,v) in enumerate(zip(F,G)):
        a=QLabel('%g'%z if z<1000 else '%gk'%(z/1000));s=QSlider();s.setRange(-1200,1200);s.setMinimumHeight(170);s.setValue(int(v*100));b=QLabel(('+' if v>0 else '')+'%g'%v);b.setMinimumWidth(25);b.setAlignment(Qt.AlignCenter)
        for x,r in((a,0),(s,1),(b,2)): x.setFont(f);g.addWidget(x,r,i+1,Qt.AlignCenter)
    r=QWidget();h=QHBoxLayout(r);h.setContentsMargins(0,6,0,0);h.addWidget(QLabel('Préréglage :'));k=QComboBox();k.addItem('Chapiteau');k.setMinimumWidth(190);h.addWidget(k);h.addWidget(QPushButton('Enregistrer sous…'));h.addWidget(QPushButton('Supprimer'));h.addStretch(1);h.addWidget(QLabel('Volume général : -3.1 dB (pour ne pas saturer)'));w.findChild(QGroupBox,'MainMainEQ').layout().addWidget(r)
if __name__=='__main__':
    page('mixer',eq).save('/tmp/t/pref-mixer.png')
    ims=[page(n,size=(1000,700)) for n in('sound','deck','library','record')]
    W=QImage(2000,1400,QImage.Format_ARGB32);p=QPainter(W)
    for i,m in enumerate(ims): p.drawImage(i%2*1000,i//2*700,m)
    p.end();W.save('/tmp/t/pref-4.png')

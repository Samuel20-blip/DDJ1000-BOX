import re,sys
sys.argv=['x'];exec(open('/tmp/t/py/prefs.py').read().split("if __name__")[0])
cp=lambda f:[n.strip() for n in re.search(r'hidden = \{(.*?)\};',open(R+f).read(),re.S).group(1).split(',')]
pages[:]=[x for x in pages if x[1] not in('colors','effects','beats','key','broadcast')]
pages.insert(2,('Contrôleurs','ctl'));pages.insert(3,('Contrôle Vinyle','vinyl'));ic['ctl']='controllers';ic['vinyl']='vinyl'
_l=L.load
def shot(n,f):
    global page
    im=None
    src=open('/tmp/t/py/prefs.py').read()
    d=L().load(R+'src/preferences/dialog/dlgpreferencesdlg.ui');d.setPalette(P);d.setStyleSheet(q)
    for l in('labelWarning','labelWarningIcon'): d.findChild(QWidget,l).hide()
    t=d.findChild(QTreeWidget,'contentsTreeWidget');t.setHeaderHidden(True);t.setIconSize(QSize(24,24));st=d.findChild(QStackedWidget,'pagesWidget')
    for lab,k in pages:
        i=QTreeWidgetItem(t,[lab]);i.setIcon(0,QIcon(R+'res/images/preferences/light/ic_preferences_%s.svg'%ic[k]))
        if k==n:
            t.setCurrentItem(i);u='src/controllers/dlgprefcontrollersdlg.ui' if k=='ctl' else 'src/preferences/dialog/dlgpref%sdlg.ui'%k
            w=L().load(R+u);trad(w,w.objectName());f(w);s=QScrollArea();s.setWidgetResizable(True);s.setWidget(w);st.addWidget(s);st.setCurrentWidget(s)
    d.findChild(QSplitter,'splitter').setSizes([190,900]);d.resize(1000,700);d.setAttribute(Qt.WA_DontShowOnScreen);d.show();app.processEvents()
    im=QImage(d.size(),QImage.Format_ARGB32);d.render(im);return im
def hid(w,l):
    for n in l:
        w.findChild(QWidget,n).hide()
def lib(w):
    hid(w,cp('src/preferences/dialog/dlgpreflibrary.cpp'));g=w.findChild(QGridLayout,'gridLayout_external_libraries');g.addWidget(QPushButton('Exporter la bibliothèque vers Engine DJ...'),g.rowCount(),0,Qt.AlignLeft)
def wav(w):
    hid(w,cp('src/preferences/dialog/dlgprefwaveform.cpp')+['waveformTypeLabel','waveformTypeComboBox','useAccelerationCheckBox','splitLeftRightCheckBox','highDetailCheckBox','waveformOverviewLabel','waveformOverviewComboBox','requiresGLSLLabel2']+[x.objectName() for x in w.findChildren(QWidget) if x.objectName().startswith('stem')]);w.findChild(QVBoxLayout,'mainLayout').addStretch(1)
def _x():pass
def ctl(w):
    hid(w,['txtControllersOverview','groupBox_mappings','groupBox_3','txtNoControllersAvailable','line_midithrough','checkBox_midithrough','txt_midithrough']);v=w.findChild(QVBoxLayout,'verticalLayout')
    v.insertWidget(0,QLabel("<b>DDJ-1000</b> : <font color='#33d14a'>connecté</font>"));v.addWidget(QCheckBox('Afficher tous les appareils et les mappings (avancé)'))
W=QImage(2000,1400,QImage.Format_ARGB32);p=QPainter(W)
for i,(n,f) in enumerate((('ctl',ctl),('library',lib),('waveform',wav),('replaygain',lambda w:None))): p.drawImage(i%2*1000,i//2*700,shot(n,f))
p.end();W.save('/tmp/t/pref-simple.png')

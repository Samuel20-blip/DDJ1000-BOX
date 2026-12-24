import os,sys,subprocess
os.environ['QT_QPA_PLATFORM']='offscreen'
from PySide6.QtWidgets import *; from PySide6.QtCore import *; from PySide6.QtGui import *; from PySide6.QtUiTools import QUiLoader
app=QApplication([]);app.setStyle('Fusion')
p=QPalette()
for r,c in((QPalette.Window,'#2d2d30'),(QPalette.Base,'#1e1e20'),(QPalette.Button,'#3a3a3e'),(QPalette.WindowText,'#f0f0f0'),(QPalette.Text,'#f0f0f0'),(QPalette.ButtonText,'#f0f0f0'),(QPalette.Highlight,'#2f7de1')): p.setColor(r,QColor(c))
app.setPalette(p);app.setFont(QFont('Inter',9))
ui=QUiLoader().load('/home/claude/ddj1000-box/src/preferences/dialog/dlgprefmixerdlg.ui')
g=ui.findChild(QGroupBox,'MainMainEQ');g.setTitle('Égaliseur principal')
c=ui.findChild(QComboBox,'comboBoxMainEq');c.addItems(['Égaliseur 31 bandes']);ui.findChild(QPushButton,'pbResetMainEq').setText('Remettre à plat')
grid=ui.findChild(QGridLayout,'slidersGridLayout');grid.setHorizontalSpacing(1)
F=[20,25,31.5,40,50,63,80,100,125,160,200,250,315,400,500,630,800,1000,1250,1600,2000,2500,3150,4000,5000,6300,8000,10000,12500,16000,20000]
G=[-3,-2,0,1.5,3,2.5,1,-1,-3,-4.5,-4,-2.5,-1,0,0,0,0,0,0,0,-1.5,-3,-2.5,-1,0,0,.5,1,1.5,1,0]
f=QFont('Inter');f.setPixelSize(10)
for i,(z,v) in enumerate(zip(F,G)):
    a=QLabel('%g'%z if z<1000 else '%gk'%(z/1000));a.setFont(f);grid.addWidget(a,0,i+1,Qt.AlignCenter)
    s=QSlider();s.setRange(-1200,1200);s.setMinimumHeight(170);s.setValue(int(v*100));grid.addWidget(s,1,i+1,Qt.AlignCenter)
    b=QLabel(('+' if v>0 else '')+'%g'%v);b.setFont(f);b.setMinimumWidth(25);b.setAlignment(Qt.AlignCenter);grid.addWidget(b,2,i+1,Qt.AlignCenter)
row=QWidget();h=QHBoxLayout(row);h.setContentsMargins(0,6,0,0);h.addWidget(QLabel('Préréglage :'));k=QComboBox();k.addItem('Chapiteau');k.setMinimumWidth(190);h.addWidget(k);h.addWidget(QPushButton('Enregistrer sous…'));h.addWidget(QPushButton('Supprimer'));h.addStretch(1);h.addWidget(QLabel(sys.argv[1]));g.layout().addWidget(row)
g.setParent(None);g.adjustSize();print('largeur necessaire',g.sizeHint().width(),'hauteur',g.sizeHint().height())
w=QWidget();l=QVBoxLayout(w);l.addWidget(g);w.adjustSize();im=QImage(w.size()*2,QImage.Format_ARGB32);im.setDevicePixelRatio(2);im.fill(QColor('#2d2d30'));w.render(im);im.save('/mnt/user-data/outputs/egaliseur-31-apercu.png')

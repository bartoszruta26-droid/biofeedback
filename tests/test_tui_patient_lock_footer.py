'''Test display-only patient footer with synthetic IDs and no device.'''
import pathlib
import subprocess
import tempfile
import unittest

ROOT=pathlib.Path(__file__).resolve().parents[1]
SOURCE=ROOT / 'src/tui/main.cpp'
HARNESS=r'''
#include <algorithm>
#include <cassert>
#include <map>
#include <mutex>
#include <string>
#include <vector>
#include "tui/TuiModel.hpp"
struct QString : std::string {
  using std::string::string;
  bool isEmpty() const { return empty(); }
};
struct QStringList : std::vector<QString> {
  int indexOf(const QString& v) const {
    auto it=std::find(begin(),end(),v);
    return it==end()?-1:static_cast<int>(it-begin());
  }
};
struct Live {
  std::mutex mutex;
  QString selectedPatientId{"26"};
  bool trainingActive=false, sessionNeedsSave=false;
  unsigned measurementDroppedCount=0;
  struct Samples { bool isEmpty()const{return true;} } measurementSamples;
};
struct Serial { bool isConnected() const {return false;} };
int LINES=25;
std::map<int,std::string> drawn;
void drawText(int y,int,const std::string& text,int maxWidth=-1){
  drawn[y]=text.substr(0,maxWidth<0?text.size():static_cast<size_t>(maxWidth));
}
void render(bool locked,int cols,int lines) {
  LINES=lines;drawn.clear(); const int x=25,width=cols-x-2;
  Serial serial; Live live; live.sessionNeedsSave=locked;
  QStringList patientIds; std::vector<std::string> patientSummaries;
  for(int i=0;i<50;++i){patientIds.emplace_back(std::to_string(i).c_str());patientSummaries.push_back("Fixture "+std::to_string(i));}
  bool patientListReady=true;
  switch(tui::Screen::Patients) {
  __PATIENT_CASE__
  default:break;
  }
  if(locked){
    assert(drawn[lines-7]=="Zmiana pacjenta zablokowana.");
    assert(drawn[lines-6]=="Do zakonczenia i zapisu sesji.");
  }else{
    assert(drawn[lines-6]=="Lewo/prawo: pacjent. A: bez przypisania.");
  }
  const int countRow=lines-(locked?8:7);
  assert(drawn[countRow].find("Pozycje ")==0);
  bool found=false;
  for (const auto& [row,text]:drawn)
    if(row>=10&&row<countRow&&text=="[WYBRANY] Fixture 26") found=true;
  assert(found);
}
int main(int argc,char** argv){
  bool locked=argc>1&&std::string(argv[1])=="locked";
  for(int cols:{72,132})for(int rows:{25,32})render(locked,cols,rows);
}
'''
class PatientFooter(unittest.TestCase):
    def test_locked_and_unlocked_keep_footer_and_selection_visible(self):
        src=SOURCE.read_text()
        start=src.index('    case tui::Screen::Patients: {',src.index('void drawModule'))
        end=src.index('    case tui::Screen::Training:',start)
        with tempfile.TemporaryDirectory() as tmp:
            source=pathlib.Path(tmp)/'test.cpp'
            executable=pathlib.Path(tmp)/'test'
            source.write_text(HARNESS.replace('__PATIENT_CASE__',src[start:end]))
            subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror','-I'+str(ROOT/'include'),str(source),str(ROOT/'src/tui/TuiModel.cpp'),'-o',str(executable)],check=True)
            for state in ('locked','unlocked'):
                with self.subTest(state=state):
                    subprocess.run([str(executable),state],check=True)
if __name__=='__main__': unittest.main()

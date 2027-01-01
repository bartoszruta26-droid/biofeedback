#pragma once
#include "games/ArcadeJourney.hpp"
#include "games/ArcadeArt.hpp"

namespace games {
struct Story {
    const char* id;
    int theme;
    const char* scenes[4];
};

inline const Story* storyFor(const QString& name)
{
    static const Story stories[] = {
        {"pong",0,{"Odbij sygnał z latarni","Przekaż sygnał przez zatokę","Utrzymaj łączność w czasie sztormu","Statki wróciły do portu"}},
        {"arkanoid",1,{"Odsłoń wejście do kopalni","Rozbij kryształową przegrodę","Uwolnij rdzeń z ostatniej komory","Kopalnia znów zasila miasto"}},
        {"flappy",2,{"Wyleć z gniazda przed świtem","Przeleć nad trzcinowiskiem","Odszukaj stado za przełęczą","Stado wyrusza na południe"}},
        {"mario",2,{"Zabierz list z doliny","Przeskocz rozpadliny na szlaku","Dotrzyj do górskiej poczty","List dotarł do schroniska"}},
        {"sin",3,{"Znajdź falę ratunkową","Dostrój odbiornik boi","Prześlij współrzędne rozbitków","Załoga uratowana"}},
        {"tan",1,{"Wyznacz trasę kolejki","Pokonaj strome zbocze","Poprowadź wagon do stacji szczytowej","Kolejka przekroczyła grań"}},
        {"cotangent",1,{"Rozpocznij zjazd do jaskini","Przejdź przez uskok","Opuść sondę do podziemnego jeziora","Sonda przesłała mapę dna"}},
        {"trapezoid",2,{"Wyrównaj pierwszy taras","Ustaw podpory akweduktu","Połącz zbiorniki na płaskowyżu","Woda dotarła na pola"}},
        {"mixed_functions",3,{"Odczytaj pierwszy sygnał","Rozpoznaj zmiany przebiegu","Złóż mapę radiową wysp","Szlak przez archipelag otwarty"}},
        {"galaga",4,{"Chroń zwiad przy księżycu","Osłaniaj konwój w pasie skał","Obroń bramę orbitalną","Konwój dotarł do bazy"}},
        {"archer",2,{"Traf w znacznik leśnej drogi","Oznacz przeprawę nad rzeką","Uruchom dzwon na wieży","Strażnicy odnaleźli szlak"}},
        {"scorched_earth",1,{"Zabezpiecz wschodni wąwóz","Utrzymaj pozycję na grani","Otwórz przejazd przez przełęcz","Przełęcz jest bezpieczna"}},
        {"car_race",1,{"Wyjedź z bazy kurierskiej","Przewieź przesyłkę przez kanion","Dowieź części do elektrowni","W mieście zapaliły się światła"}},
        {"precision_crane",0,{"Rozładuj pierwszy statek","Zbuduj filary nabrzeża","Ustaw przęsło mostu","Port połączył oba brzegi"}},
        {"rhythm_force",3,{"Włącz nadajnik rytmu","Zgraj dwie stacje przekaźnikowe","Przywróć wspólny puls sieci","Stacje pracują w jednym rytmie"}},
        {"force_maze",1,{"Odnajdź kryształowy korytarz","Zbierz światło w labiryncie","Wyprowadź ekspedycję na powierzchnię","Ostatnia brama otwarta"}},
        {"balance_tower",0,{"Ustaw fundament latarni","Wznieś wieżę nad falochronem","Zamontuj lampę na szczycie","Latarnia wskazuje drogę statkom"}},
        {"reaction_force",3,{"Rozpoznaj sygnał centrali","Przechwyć serię alarmów","Przekaż ostatni komunikat","Centrala potwierdziła odbiór"}},
        {"space_docking",4,{"Połącz się z modułem zwiadu","Uzupełnij zapasy na orbicie","Zacumuj przy stacji powrotnej","Misja orbitalna zakończona"}},
        {"submarine_pilot",0,{"Zanurz się przy rafie","Przeszukaj zatopiony wrak","Wyprowadź sondę z głębin","Sonda wróciła na pokład"}},
        {"memory_force",2,{"Odczytaj sygnał sondy","Powtórz kod dostępu","Przywróć łączność z bazą","Baza potwierdziła odbiór"}}
    };
    const auto id = canonicalGameId(name);
    for (const auto& item : stories) if (id == QLatin1String(item.id)) return &item;
    return nullptr;
}

struct StoryRun {
    int stage = 0, progress = 0;
    int goal(const Mission& m) const { return stage < 3 ? (stage+1)*m.points : 0; }
    bool advance(const Mission& m, int change) {
        if (stage >= 3) return false;
        progress = int(qBound<qint64>(0, qint64(progress)+change, goal(m)));
        if (progress < goal(m)) return false;
        ++stage;
        progress = 0;
        return true;
    }
};

// Fixed-size panoramas stay reusable across window sizes. Only the foreground moves.
inline void panorama(QPainter& p, QRectF box, const Story& story, int stage, double time, int quality)
{
    const QColor accents[] = {QColor(49,214,220),QColor(255,154,81),QColor(150,224,98),
                              QColor(215,130,255),QColor(99,165,255)};
    const QColor light = accents[story.theme];
    p.save();
    p.setClipRect(box);
    const auto key = QStringLiteral("biofeedback.story.1.%1.%2").arg(story.theme).arg(stage);
    p.fillRect(box,QColor(11,24,46));
    art::paintTexture(p,box,key,QSize(640,240),[&](QImage& image) {
        image.fill(QColor(11,24,46));
        QPainter b(&image);
        b.setPen(Qt::NoPen);
        for (int y=0;y<240;++y)
            b.fillRect(0,y,640,1,QColor(light.red(),light.green(),light.blue(),y/2));
        b.setBrush(light.lighter(140));
        b.drawEllipse(QPointF(455-stage*92,96-stage*13),38,38);
        for (int i=0;i<62;++i) b.drawEllipse(QPointF(i*137%640,i*i*13%120),1,1);
        for (int layer=0;layer<3;++layer) {
            b.setBrush(QColor(14+layer*5,36+layer*6,57+layer*8));
            QPolygonF shape;
            shape << QPointF(0,240);
            for (int x=0;x<=640;x+=4) {
                double y=144+layer*29;
                switch (story.theme) {
                case 0: y+=7*std::sin(x*.057+layer); break;
                case 1: y-=std::abs((x+layer*60)%168-84)*.8; break;
                case 2: y+=23*std::sin(x*.022+layer); break;
                case 3: y+=20*std::sin(x*.046+stage+layer); break;
                default: y+=19*std::cos(x*.014+layer*2); break;
                }
                shape << QPointF(x,y);
            }
            shape << QPointF(640,240);
            b.drawPolygon(shape);
        }
    });
    p.translate(box.topLeft());
    p.scale(box.width()/640,box.height()/240);
    const double t = quality == 2 ? 0 : time;
    if (quality < 2) {
        p.save();
        const double x = 70 + 180*t;
        p.translate(x, 155 + 9*std::sin(t*4));
        p.setPen(Qt::NoPen);
        p.setBrush(light);
        if (story.theme == 0) {
            p.rotate(5*std::sin(t*4));
            p.drawRoundedRect(QRectF(-31,-9,62,18),9,9);
            p.drawRect(QRectF(-7,-17,13,9));
            for (int i=0;i<5;++i) {
                double d = std::fmod(t*30+11*i,55.);
                p.drawEllipse(QPointF(-35-d,-d*d*.009),2.,2.);
            }
        } else if (story.theme == 1) {
            p.drawRoundedRect(QRectF(-29,-14,58,18),6,6);
            p.drawRoundedRect(QRectF(-15,-23,27,13),5,5);
            for (double offset : {-17.,17.}) {
                p.save();
                p.translate(offset,4.);
                p.rotate(t*560);
                p.setBrush(QColor(13,20,37));
                p.drawEllipse(QPointF(),8.,8.);
                p.setPen(QPen(light,2));
                p.drawLine(-5,0,5,0);
                p.restore();
            }
        } else if (story.theme == 2) {
            p.setPen(QPen(light,4,Qt::SolidLine,Qt::RoundCap));
            for (int i=0;i<3;++i) {
                const QPointF origin(-37*i,-18*i);
                const double flap = 12*std::sin(10*t+i);
                p.drawLine(origin,origin+QPointF(-16,flap));
                p.drawLine(origin,origin+QPointF(16,flap));
            }
        } else if (story.theme == 3) {
            for (int i=-9;i<=9;++i) {
                const double amp = 5+25*std::abs(std::sin(i*.46+t*5));
                p.drawRoundedRect(QRectF(i*6,-amp,4,2*amp),2,2);
            }
        } else {
            p.rotate(-10);
            QPolygonF craft;
            craft << QPointF(35,0) << QPointF(-20,-18) << QPointF(-10,0) << QPointF(-20,18);
            p.drawPolygon(craft);
            p.setBrush(QColor(255,182,89));
            p.drawEllipse(QPointF(-24,0),10+3*std::sin(t*21),4.);
        }
        p.restore();
    }
    const QPointF beacon(90+stage*150,120+10*std::sin(3*t));
    if (!quality) art::glow(p,beacon,60,light);
    p.setPen(QPen(light,3));
    p.setBrush(Qt::NoBrush);
    for (int i=0;i<(quality ? 1 : 3);++i) {
        const double r=10+std::fmod(t*22+i*12,36.);
        p.drawEllipse(beacon,r,r);
    }
    p.setBrush(Qt::white);
    p.drawEllipse(beacon,6,6);
    p.restore();
}
}

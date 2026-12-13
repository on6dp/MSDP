/* MSDP ScoreBoard
 * ON6DP 2026: live contest score, posted to an online scoreboard.
 * May be used under the terms of the GNU General Public License (GPL)
 */
#include "scoreboard.h"

#include <math.h>
#include <algorithm>

#include <QSettings>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <QTimer>
#include <QTimeZone>
#include <QXmlStreamWriter>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QSaveFile>
#include <QFile>
#include <QSet>
#include <QMap>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QLineEdit>
#include <QCheckBox>
#include <QComboBox>
#include <QSpinBox>
#include <QDateTimeEdit>
#include <QLabel>
#include <QPushButton>
#include <QMessageBox>

#include "../config.h"
#include "../HvDecodeList/hvcty.h"
#define _BANDS_H_
#define _LAMBDA_H_
#include "../config_band_all.h"

static const char *const sb_default_url = "https://contestonlinescore.com/post/";
static const char *const sb_date_format = "yyyy-MM-dd HH:mm";
static const double sb_pi = 3.14159265358979323846;

// centre of a 4 character locator (the WW Digi rules measure between grid square centres)
static bool sb_grid_centre(const QString &grid, double &lat, double &lon)
{
    QString g = grid.trimmed().toUpper();
    if (g.size() < 4) return false;
    int a = g.at(0).unicode() - 'A';
    int b = g.at(1).unicode() - 'A';
    int c = g.at(2).unicode() - '0';
    int d = g.at(3).unicode() - '0';
    if (a < 0 || a > 17 || b < 0 || b > 17 || c < 0 || c > 9 || d < 0 || d > 9) return false;
    lon = -180.0 + 20.0*a + 2.0*c + 1.0;
    lat = -90.0 + 10.0*b + 1.0*d + 0.5;
    return true;
}
// great circle distance in km, -1 when a locator is not usable
static double sb_grid_distance(const QString &from, const QString &to)
{
    double lat1, lon1, lat2, lon2;
    if (!sb_grid_centre(from, lat1, lon1) || !sb_grid_centre(to, lat2, lon2)) return -1.0;
    const double rad = sb_pi/180.0;
    double dlat = (lat2 - lat1)*rad;
    double dlon = (lon2 - lon1)*rad;
    double h = sin(dlat/2.0)*sin(dlat/2.0) + cos(lat1*rad)*cos(lat2*rad)*sin(dlon/2.0)*sin(dlon/2.0);
    if (h > 1.0) h = 1.0;
    return 2.0*6371.0*asin(sqrt(h));
}
// "14 MHz" of MSHV -> "20M", its wavelength name
static QString sb_lambda(const QString &band)
{
    for (int i = 0; i < COUNT_BANDS; ++i)
    {
        if (lst_bands[i] == band) return lst_lambda[i];
    }
    return band;
}
// "20M" -> "20", "70CM" -> "70cm", as the scoreboards name bands in the breakdown
static QString sb_board_band(const QString &band)
{
    QString b = band.trimmed().toUpper();
    if (b.endsWith("CM") || b.endsWith("MM")) return b.toLower();
    if (b.endsWith('M')) b.chop(1);
    return b;
}
// metres, to sort the breakdown from 160 m down
static double sb_band_metres(const QString &band)
{
    QString b = band.trimmed().toUpper();
    if (b.endsWith("CM"))
    {
        b.chop(2);
        return b.toDouble()/100.0;
    }
    if (b.endsWith("MM"))
    {
        b.chop(2);
        return b.toDouble()/1000.0;
    }
    if (b.endsWith('M')) b.chop(1);
    return b.toDouble();
}
static bool sb_row_less(const QString &lb, const QString &lm, const QString &rb, const QString &rm)
{
    double l = sb_band_metres(lb);
    double r = sb_band_metres(rb);
    if (l != r) return l > r;
    return lm < rm;
}

ScoreBoard::ScoreBoard(QString app_path, bool french, QWidget *parent)
        : QObject(parent)
{
    s_parent = parent;
    s_french = french;
    pending_ = nullptr;
    s_log_path = app_path+"/settings/ms_scoreboard_log.json";
    settings_ = new QSettings(app_path+"/settings/ms_scoreboard.ini", QSettings::IniFormat, this);
    network_manager_ = new QNetworkAccessManager(this);
    timer_ = new QTimer(this);
    read_settings();
    load_log();
    connect(timer_, &QTimer::timeout, this, [this] {post(false);});
    arm_timer();
}
ScoreBoard::~ScoreBoard()
{}
QString ScoreBoard::T(const char *en, const char *fr) const
{
    return QString::fromUtf8(s_french ? fr : en);
}
void ScoreBoard::read_settings()
{
    enabled_ = settings_->value("Enabled", false).toBool();
    url_ = settings_->value("URL", sb_default_url).toString();
    user_ = settings_->value("User").toString();
    password_ = settings_->value("Password").toString();
    interval_min_ = qBound(1, settings_->value("IntervalMinutes", 2).toInt(), 30);
    contest_id_ = settings_->value("ContestId", "WW-DIGI").toString();
    rules_ = settings_->value("Rules", (int)WWDigi).toInt();
    points_per_qso_ = qBound(1, settings_->value("PointsPerQSO", 1).toInt(), 100);
    mult_type_ = settings_->value("MultType", (int)Country).toInt();
    mult_per_band_ = settings_->value("MultPerBand", true).toBool();
    dupe_per_mode_ = settings_->value("DupePerMode", false).toBool();
    start_ = QDateTime::fromString(settings_->value("Start").toString(), sb_date_format);
    start_.setTimeZone(QTimeZone::UTC);
    end_ = QDateTime::fromString(settings_->value("End").toString(), sb_date_format);
    end_.setTimeZone(QTimeZone::UTC);
    my_call_ = settings_->value("MyCall").toString();
    my_grid_ = settings_->value("MyGrid").toString();
    power_ = settings_->value("Power", "LOW").toString();
    assisted_ = settings_->value("Assisted", true).toBool();
    club_ = settings_->value("Club").toString();
}
void ScoreBoard::write_settings() const
{
    settings_->setValue("Enabled", enabled_);
    settings_->setValue("URL", url_);
    settings_->setValue("User", user_);
    settings_->setValue("Password", password_);
    settings_->setValue("IntervalMinutes", interval_min_);
    settings_->setValue("ContestId", contest_id_);
    settings_->setValue("Rules", rules_);
    settings_->setValue("PointsPerQSO", points_per_qso_);
    settings_->setValue("MultType", mult_type_);
    settings_->setValue("MultPerBand", mult_per_band_);
    settings_->setValue("DupePerMode", dupe_per_mode_);
    settings_->setValue("Start", start_.toString(sb_date_format));
    settings_->setValue("End", end_.toString(sb_date_format));
    settings_->setValue("MyCall", my_call_);
    settings_->setValue("MyGrid", my_grid_);
    settings_->setValue("Power", power_);
    settings_->setValue("Assisted", assisted_);
    settings_->setValue("Club", club_);
    settings_->sync();
}
void ScoreBoard::load_log()
{
    log_.clear();
    QFile file(s_log_path);
    if (!file.open(QIODevice::ReadOnly)) return;
    const QJsonArray array = QJsonDocument::fromJson(file.readAll()).array();
    for (int i = 0; i < array.size(); ++i)
    {
        const QJsonObject o = array.at(i).toObject();
        QSO qso;
        qso.call = o.value("call").toString();
        qso.grid = o.value("grid").toString();
        qso.band = o.value("band").toString();
        qso.mode = o.value("mode").toString();
        qso.country = o.value("country").toString();
        qso.time = QDateTime::fromSecsSinceEpoch((qint64)o.value("time").toDouble(), QTimeZone::UTC);
        qso.points = 0;
        qso.dupe = false;
        if (!qso.call.isEmpty()) log_.append(qso);
    }
}
void ScoreBoard::save_log() const
{
    QJsonArray array;
    for (int i = 0; i < log_.size(); ++i)
    {
        const QSO &qso = log_.at(i);
        QJsonObject o;
        o.insert("call", qso.call);
        o.insert("grid", qso.grid);
        o.insert("band", qso.band);
        o.insert("mode", qso.mode);
        o.insert("country", qso.country);
        o.insert("time", (double)qso.time.toSecsSinceEpoch());
        array.append(o);
    }
    QSaveFile file(s_log_path);
    if (!file.open(QIODevice::WriteOnly)) return;
    file.write(QJsonDocument(array).toJson(QJsonDocument::Compact));
    file.commit();
}
bool ScoreBoard::in_period(const QDateTime &t) const
{
    if (!start_.isValid() || !end_.isValid()) return false;
    return t >= start_ && t <= end_;
}
// lst: the log row of HvLogW: 0 date start, 1 time start, 2 date end, 3 time end (yyyyMMdd, hh:mm, UTC),
// 4 call, 5 locator, 8 mode, 9 band ("14 MHz")
void ScoreBoard::LoggedQso(QStringList lst, QString my_call, QString my_grid)
{
    if (!enabled_ || lst.size() < 10) return;
    QDateTime t = QDateTime::fromString(lst.at(2)+" "+lst.at(3), "yyyyMMdd hh:mm");
    if (!t.isValid()) t = QDateTime::fromString(lst.at(0)+" "+lst.at(1), "yyyyMMdd hh:mm");
    if (!t.isValid()) return;
    t.setTimeZone(QTimeZone::UTC);
    if (!in_period(t)) return;
    if (my_call_.isEmpty()) my_call_ = my_call.trimmed().toUpper();
    if (!my_grid.trimmed().isEmpty()) my_grid_ = my_grid.trimmed().toUpper();
    QSO qso;
    qso.call = lst.at(4).trimmed().toUpper();
    qso.grid = lst.at(5).trimmed().toUpper().left(4);
    qso.band = sb_lambda(lst.at(9).trimmed());
    qso.mode = lst.at(8).trimmed().toUpper();
    qso.time = t;
    qso.points = 0;
    qso.dupe = false;
    if (qso.call.isEmpty()) return;
    HvCty cty(0);	// 0: the country table the program has already read
    qso.country = cty.FindCountry(qso.call, false);
    log_.append(qso);
    save_log();
    emit StatusChanged();
}
QString ScoreBoard::mult_id() const
{
    if (rules_ == WWDigi) return "gridsquare";
    if (mult_type_ == Country) return "country";
    if (mult_type_ == GridField || mult_type_ == Grid4) return "gridsquare";
    return QString();
}
ScoreBoard::Result ScoreBoard::score()
{
    Result result;
    result.qsos = 0;
    result.dupes = 0;
    result.points = 0;
    result.mults = 0;
    result.score = 0;
    QMap<QString, BandMode> rows;	// band|mode
    QSet<QString> worked;		// dupe keys
    QSet<QString> mults;		// multiplier keys
    const bool wwdigi = (rules_ == WWDigi);
    const int mult_type = wwdigi ? (int)GridField : mult_type_;
    const bool per_band = wwdigi ? true : mult_per_band_;
    const bool per_mode = wwdigi ? false : dupe_per_mode_;

    for (int i = 0; i < log_.size(); ++i)
    {
        QSO &qso = log_[i];
        qso.points = 0;
        qso.dupe = false;
        if (!in_period(qso.time)) continue;	// the period changed since it was logged

        QString dupe_key = qso.call+"|"+qso.band;
        if (per_mode) dupe_key += "|"+qso.mode;
        if (worked.contains(dupe_key))
        {
            qso.dupe = true;
            result.dupes++;
            continue;
        }
        worked.insert(dupe_key);

        if (wwdigi)
        {	// one point, plus one for each 3000 km between grid square centres
            double km = sb_grid_distance(my_grid_, qso.grid);
            qso.points = 1 + (km > 0.0 ? (int)(km/3000.0) : 0);
        }
        else qso.points = points_per_qso_;

        QString mult;
        if (mult_type == Country) mult = qso.country;
        else if (mult_type == GridField && qso.grid.size() >= 2) mult = qso.grid.left(2);
        else if (mult_type == Grid4 && qso.grid.size() >= 4) mult = qso.grid.left(4);
        if (mult_type == Country && mult == "Unknown") mult.clear();
        bool new_mult = false;
        if (!mult.isEmpty())
        {
            QString mult_key = mult;
            if (per_band) mult_key += "|"+qso.band;
            if (!mults.contains(mult_key))
            {
                mults.insert(mult_key);
                new_mult = true;
            }
        }

        QString row_key = qso.band+"|"+qso.mode;
        if (!rows.contains(row_key))
        {
            BandMode bm;
            bm.band = qso.band;
            bm.mode = qso.mode;
            bm.qsos = 0;
            bm.points = 0;
            bm.mults = 0;
            rows.insert(row_key, bm);
        }
        BandMode &row = rows[row_key];
        row.qsos++;
        row.points += qso.points;
        if (new_mult) row.mults++;
        result.qsos++;
        result.points += qso.points;
        if (new_mult) result.mults++;
    }

    result.rows = rows.values();
    std::sort(result.rows.begin(), result.rows.end(), [](const BandMode &l, const BandMode &r)
              {
                  return sb_row_less(l.band, l.mode, r.band, r.mode);
              });
    if (mult_id().isEmpty()) result.score = (qint64)result.points;
    else result.score = (qint64)result.points*(qint64)result.mults;
    return result;
}
QString ScoreBoard::summary(const Result &result) const
{
    if (mult_id().isEmpty())
    {
        return T("Contest %1: %2 QSOs, %3 points", "Contest %1 : %2 QSO, %3 points")
               .arg(contest_id_).arg(result.qsos).arg(result.points);
    }
    return T("Contest %1: %2 QSOs, %3 points x %4 mults = %5", "Contest %1 : %2 QSO, %3 points x %4 multis = %5")
           .arg(contest_id_).arg(result.qsos).arg(result.points).arg(result.mults).arg(result.score);
}
QByteArray ScoreBoard::xml(const Result &result) const
{
    QByteArray data;
    QXmlStreamWriter w(&data);
    w.setAutoFormatting(true);
    w.writeStartDocument();
    w.writeStartElement("dynamicresults");
    w.writeTextElement("contest", contest_id_);
    w.writeTextElement("call", my_call_);
    w.writeTextElement("ops", my_call_);

    w.writeStartElement("class");
    w.writeAttribute("power", power_);
    w.writeAttribute("assisted", assisted_ ? "ASSISTED" : "NON-ASSISTED");
    w.writeAttribute("transmitter", "ONE");
    w.writeAttribute("ops", "SINGLE-OP");
    w.writeAttribute("bands", "ALL");
    w.writeAttribute("mode", "DIGI");
    w.writeAttribute("overlay", "N/A");
    w.writeEndElement();

    w.writeTextElement("club", club_);
    w.writeTextElement("soft", "MSDP");
    w.writeTextElement("version", VER_MS);

    w.writeStartElement("qth");
    w.writeTextElement(my_grid_.size() >= 6 ? "grid6" : "grid4", my_grid_);
    w.writeEndElement();

    const QString id = mult_id();
    auto row = [&w, &id](const char *element, const QString &band, const QString &mode, int value, bool mult)
               {
                   w.writeStartElement(element);
                   w.writeAttribute("band", band);
                   w.writeAttribute("mode", mode);
                   if (mult)
                   {	// both spellings are in use among loggers and scoreboards
                       w.writeAttribute("typ", id);
                       w.writeAttribute("type", id);
                   }
                   w.writeCharacters(QString::number(value));
                   w.writeEndElement();
               };

    w.writeStartElement("breakdown");
    for (int i = 0; i < result.rows.size(); ++i)
        row("qso", sb_board_band(result.rows.at(i).band), result.rows.at(i).mode, result.rows.at(i).qsos, false);
    row("qso", "total", "ALL", result.qsos, false);
    if (!id.isEmpty())
    {
        for (int i = 0; i < result.rows.size(); ++i)
            row("mult", sb_board_band(result.rows.at(i).band), result.rows.at(i).mode, result.rows.at(i).mults, true);
        row("mult", "total", "ALL", result.mults, true);
    }
    for (int i = 0; i < result.rows.size(); ++i)
        row("point", sb_board_band(result.rows.at(i).band), result.rows.at(i).mode, result.rows.at(i).points, false);
    row("point", "total", "ALL", result.points, false);
    w.writeEndElement();

    w.writeTextElement("score", QString::number(result.score));
    w.writeTextElement("timestamp", QDateTime::currentDateTimeUtc().toString("yyyy-MM-dd HH:mm:ss"));
    w.writeEndElement();
    w.writeEndDocument();
    return data;
}
void ScoreBoard::arm_timer()
{
    if (enabled_) timer_->start(interval_min_*60*1000);
    else timer_->stop();
}
// timed posts go out only during the contest and once there is a QSO;
// "Send now" in the dialog (manual) posts whatever there is
void ScoreBoard::post(bool manual)
{
    if (pending_) return;
    if (!manual)
    {
        if (!enabled_) return;
        // a last post may follow the end by up to one interval
        QDateTime now = QDateTime::currentDateTimeUtc();
        if (!start_.isValid() || !end_.isValid() || now < start_ || now > end_.addSecs(interval_min_*60)) return;
    }
    Result result = score();
    if (!manual && result.qsos == 0) return;
    QUrl url(url_.trimmed());
    if (!url.isValid() || url.scheme().isEmpty() || my_call_.isEmpty())
    {
        last_status_ = T("Scoreboard: check the address and the callsign", "Score Board : vérifiez l'adresse et l'indicatif");
        emit StatusChanged();
        return;
    }
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/xml");
    request.setRawHeader("User-Agent", "MSDP");
    QString user = user_.trimmed().isEmpty() ? my_call_ : user_.trimmed();
    request.setRawHeader("Authorization", "Basic "+(user+":"+password_).toUtf8().toBase64());
    QNetworkReply *reply = network_manager_->post(request, xml(result));
    pending_ = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] {on_reply(reply);});
}
void ScoreBoard::on_reply(QNetworkReply *reply)
{
    pending_ = nullptr;
    reply->deleteLater();
    QString body = QString::fromUtf8(reply->readAll()).simplified().left(200);
    int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    bool ok = (reply->error() == QNetworkReply::NoError);
    // the Contest Online ScoreBoard answers in JSON, with its own status
    QJsonObject json = QJsonDocument::fromJson(body.toUtf8()).object();
    QString detail = body;
    if (!json.isEmpty())
    {
        QJsonValue status = json.value("status");
        int code = status.isString() ? status.toString().toInt() : status.toInt();
        if (code != 0 && code != 200) ok = false;
        const char *const keys[4] = {"message", "msg", "description", "result"};
        for (int i = 0; i < 4; ++i)
        {
            if (json.value(keys[i]).isString())
            {
                detail = json.value(keys[i]).toString();
                break;
            }
        }
    }
    if (ok)
    {
        last_status_ = T("Scoreboard: score sent at %1 UTC (%2)", "Score Board : score envoyé à %1 UTC (%2)")
                       .arg(QDateTime::currentDateTimeUtc().toString("HH:mm")).arg(detail.isEmpty() ? QString("OK") : detail);
    }
    else
    {
        QString why = detail;
        if (why.isEmpty()) why = (http != 0) ? QString("HTTP %1").arg(http) : reply->errorString();
        last_status_ = T("Scoreboard: sending failed (%1)", "Score Board : échec de l'envoi (%1)").arg(why);
    }
    emit StatusChanged();
}
void ScoreBoard::Exec()
{
    QDialog dialog(s_parent);
    dialog.setWindowTitle("MSDP - "+T("Contest scoreboard", "Score Board de contest"));

    // scoreboard
    QGroupBox *board_box = new QGroupBox(T("Online scoreboard", "Score Board en ligne"));
    QCheckBox *enable = new QCheckBox(T("Score the contest and send my score to the scoreboard",
                                        "Calculer le score du contest et l'envoyer au Score Board"));
    enable->setChecked(enabled_);
    QLineEdit *url = new QLineEdit(url_);
    QLineEdit *user = new QLineEdit(user_);
    QLineEdit *password = new QLineEdit(password_);
    password->setEchoMode(QLineEdit::Password);
    QSpinBox *interval = new QSpinBox();
    interval->setRange(1, 30);
    interval->setSuffix(" min");
    interval->setValue(interval_min_);
    QFormLayout *board_form = new QFormLayout(board_box);
    board_form->addRow(enable);
    board_form->addRow(T("Address:", "Adresse :"), url);
    board_form->addRow(T("User (callsign):", "Utilisateur (indicatif) :"), user);
    board_form->addRow(T("Password:", "Mot de passe :"), password);
    board_form->addRow(T("Send every:", "Envoyer toutes les :"), interval);
    board_form->addRow(new QLabel(T("The account is the one registered on the scoreboard site.",
                                    "Le compte est celui enregistré sur le site du Score Board.")));

    // contest
    QGroupBox *contest_box = new QGroupBox("Contest");
    QComboBox *rules = new QComboBox();
    rules->addItem(T("WW Digi (distance points, grid fields per band)",
                     "WW Digi (points à la distance, champs de locator par bande)"), (int)WWDigi);
    rules->addItem(T("Other contest (set the rules below)", "Autre contest (règles à définir ci-dessous)"), (int)Generic);
    rules->setCurrentIndex(rules_ == Generic ? 1 : 0);
    QLineEdit *contest_id = new QLineEdit(contest_id_);
    contest_id->setToolTip(T("Contest name as the scoreboard knows it (Cabrillo contest ID), for example WW-DIGI",
                             "Nom du contest tel que le Score Board le connaît (identifiant Cabrillo), par exemple WW-DIGI"));
    QDateTime now = QDateTime::currentDateTimeUtc();
    QDateTimeEdit *start = new QDateTimeEdit();
    start->setTimeZone(QTimeZone::UTC);
    start->setDisplayFormat(sb_date_format);
    start->setCalendarPopup(true);
    start->setDateTime(start_.isValid() ? start_ : now);
    QDateTimeEdit *end = new QDateTimeEdit();
    end->setTimeZone(QTimeZone::UTC);
    end->setDisplayFormat(sb_date_format);
    end->setCalendarPopup(true);
    end->setDateTime(end_.isValid() ? end_ : now.addSecs(24*3600));
    QSpinBox *points = new QSpinBox();
    points->setRange(1, 100);
    points->setValue(points_per_qso_);
    QComboBox *mult = new QComboBox();
    mult->addItem(T("None", "Aucun"), (int)NoMult);
    mult->addItem(T("DXCC countries", "Pays DXCC"), (int)Country);
    mult->addItem(T("Grid fields (JO)", "Champs de locator (JO)"), (int)GridField);
    mult->addItem(T("Grid squares (JO20)", "Carrés locator (JO20)"), (int)Grid4);
    mult->setCurrentIndex(qMax(0, mult->findData(mult_type_)));
    QCheckBox *per_band = new QCheckBox(T("Multipliers count again on each band",
                                          "Les multiplicateurs comptent à nouveau sur chaque bande"));
    per_band->setChecked(mult_per_band_);
    QCheckBox *per_mode = new QCheckBox(T("A station may be worked once per mode on each band (FT8 and FT4)",
                                          "Une station peut être contactée une fois par mode sur chaque bande (FT8 et FT4)"));
    per_mode->setChecked(dupe_per_mode_);
    QFormLayout *contest_form = new QFormLayout(contest_box);
    contest_form->addRow(T("Rules:", "Règles :"), rules);
    contest_form->addRow(T("Contest ID:", "Identifiant du contest :"), contest_id);
    contest_form->addRow(T("Start (UTC):", "Début (UTC) :"), start);
    contest_form->addRow(T("End (UTC):", "Fin (UTC) :"), end);
    contest_form->addRow(T("Points per QSO:", "Points par QSO :"), points);
    contest_form->addRow(T("Multipliers:", "Multiplicateurs :"), mult);
    contest_form->addRow(per_band);
    contest_form->addRow(per_mode);
    contest_form->addRow(new QLabel(T("Only QSOs logged between start and end are counted.",
                                      "Seuls les QSO enregistrés entre le début et la fin sont comptés.")));
    auto rules_changed = [rules, points, mult, per_band, per_mode, contest_id](bool set_id)
                         {
                             bool generic = (rules->currentData().toInt() == (int)Generic);
                             points->setEnabled(generic);
                             mult->setEnabled(generic);
                             per_band->setEnabled(generic);
                             per_mode->setEnabled(generic);
                             if (set_id && !generic) contest_id->setText("WW-DIGI");
                         };
    connect(rules, &QComboBox::activated, &dialog, [rules_changed](int) {rules_changed(true);});
    rules_changed(false);

    // entry
    QGroupBox *entry_box = new QGroupBox(T("My entry", "Ma participation"));
    QLineEdit *call = new QLineEdit(my_call_);
    QLineEdit *grid = new QLineEdit(my_grid_);
    QComboBox *power = new QComboBox();
    power->addItems(QStringList() << "HIGH" << "LOW" << "QRP");
    power->setCurrentIndex(qMax(0, power->findText(power_)));
    QCheckBox *assisted = new QCheckBox(T("Assisted", "Assisté"));
    assisted->setChecked(assisted_);
    QLineEdit *club = new QLineEdit(club_);
    QFormLayout *entry_form = new QFormLayout(entry_box);
    entry_form->addRow(T("Callsign:", "Indicatif :"), call);
    entry_form->addRow(T("Locator:", "Locator :"), grid);
    entry_form->addRow(T("Power:", "Puissance :"), power);
    entry_form->addRow(assisted);
    entry_form->addRow("Club:", club);

    // state
    QGroupBox *state_box = new QGroupBox("Score");
    QLabel *state = new QLabel();
    state->setWordWrap(true);
    QPushButton *send_now = new QPushButton(T("Send now", "Envoyer maintenant"));
    QPushButton *reset = new QPushButton(T("Clear the contest QSOs...", "Effacer les QSO du contest..."));
    QHBoxLayout *state_buttons = new QHBoxLayout();
    state_buttons->addWidget(send_now);
    state_buttons->addWidget(reset);
    state_buttons->addStretch();
    QVBoxLayout *state_layout = new QVBoxLayout(state_box);
    state_layout->addWidget(state);
    state_layout->addLayout(state_buttons);

    auto apply = [=]()
                 {
                     enabled_ = enable->isChecked();
                     url_ = url->text().trimmed();
                     user_ = user->text().trimmed().toUpper();
                     password_ = password->text();
                     interval_min_ = interval->value();
                     rules_ = rules->currentData().toInt();
                     contest_id_ = contest_id->text().trimmed();
                     start_ = start->dateTime().toUTC();
                     end_ = end->dateTime().toUTC();
                     points_per_qso_ = points->value();
                     mult_type_ = mult->currentData().toInt();
                     mult_per_band_ = per_band->isChecked();
                     dupe_per_mode_ = per_mode->isChecked();
                     my_call_ = call->text().trimmed().toUpper();
                     my_grid_ = grid->text().trimmed().toUpper();
                     power_ = power->currentText();
                     assisted_ = assisted->isChecked();
                     club_ = club->text().trimmed();
                     write_settings();
                     arm_timer();
                 };
    auto show_state = [=]()
                      {
                          Result result = score();
                          QString text = summary(result);
                          if (result.dupes > 0) text += T(" (%1 dupes not counted)", " (%1 doubles non comptés)").arg(result.dupes);
                          if (!last_status_.isEmpty()) text += "\n"+last_status_;
                          state->setText(text);
                      };
    show_state();
    QMetaObject::Connection shown = connect(this, &ScoreBoard::StatusChanged, &dialog, show_state);

    connect(send_now, &QPushButton::clicked, &dialog, [=]()
            {
                apply();
                show_state();
                post(true);
            });
    QDialog *pdialog = &dialog;
    connect(reset, &QPushButton::clicked, &dialog, [=]()
            {
                QString q = T("Clear the %1 QSOs kept for the contest score?\nThe MSDP log itself is not touched.",
                              "Effacer les %1 QSO gardés pour le score du contest ?\nLe log de MSDP lui-même n'est pas touché.")
                            .arg(log_.size());
                if (QMessageBox::question(pdialog, pdialog->windowTitle(), q) != QMessageBox::Yes) return;
                log_.clear();
                save_log();
                show_state();
            });

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    QVBoxLayout *layout = new QVBoxLayout(&dialog);
    layout->addWidget(board_box);
    layout->addWidget(contest_box);
    layout->addWidget(entry_box);
    layout->addWidget(state_box);
    layout->addWidget(buttons);

    if (dialog.exec() == QDialog::Accepted)
    {
        apply();
        if (end_ <= start_)
        {
            QMessageBox::warning(s_parent, dialog.windowTitle(),
                                 T("The contest end is not after its start: no QSO will be counted.",
                                   "La fin du contest n'est pas après son début : aucun QSO ne sera compté."));
        }
    }
    disconnect(shown);
}

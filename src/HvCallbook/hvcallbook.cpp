/* MSDP HvCallbook
 * ON6DP 2026: callbook panel filled from the QRZ.com XML service.
 * May be used under the terms of the GNU General Public License (GPL)
 */
#include "hvcallbook.h"

#include <QSettings>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <QUrlQuery>
#include <QTimer>
#include <QXmlStreamReader>
#include <QRegularExpression>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFont>

static const char *const cb_url = "https://xmldata.qrz.com/xml/current/";

HvCallbook::HvCallbook(QString app_path, bool french, QWidget *parent)
        : QFrame(parent)
{
    s_french = french;
    busy_ = false;
    tries_ = 0;
    settings_ = new QSettings(app_path+"/settings/ms_callbook.ini", QSettings::IniFormat, this);
    net_ = new QNetworkAccessManager(this);
    timer_ = new QTimer(this);
    timer_->setSingleShot(true);
    connect(timer_, SIGNAL(timeout()), this, SLOT(LookupNow()));

    l_call = new QLabel();
    QFont fb = l_call->font();
    fb.setBold(true);
    l_call->setFont(fb);
    l_status = new QLabel();
    l_status->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    le_name = new QLineEdit();
    le_addr = new QLineEdit();
    le_city = new QLineEdit();
    le_country = new QLineEdit();
    le_grid = new QLineEdit();
    le_qsl = new QLineEdit();
    QLineEdit *all[6] = {le_name, le_addr, le_city, le_country, le_grid, le_qsl};
    for (int i = 0; i < 6; ++i)
    {
        all[i]->setReadOnly(true);
        all[i]->setFixedHeight(21);
    }
    le_grid->setMaximumWidth(80);

    QPushButton *pb_qrz = new QPushButton("QRZ.com...");
    pb_qrz->setFixedHeight(21);
    pb_qrz->setToolTip(T("QRZ.com account used to fill this panel", "Compte QRZ.com utilisé pour remplir ce panneau"));
    connect(pb_qrz, SIGNAL(clicked()), this, SLOT(Settings()));
    QPushButton *pb_log = new QPushButton("LOG -> SWISSLOG Web");
    pb_log->setFixedHeight(21);
    pb_log->setToolTip(T("Logs the QSO, as ADD TO LOG does; it is sent to SWISSLOG Web with the name and address shown here (File menu > SWISSLOG Web...)",
                         "Enregistre le QSO, comme ADD TO LOG ; il part vers SWISSLOG Web avec le nom et l'adresse affichés ici (menu Fichier > SWISSLOG Web...)"));
    connect(pb_log, SIGNAL(clicked()), this, SIGNAL(EmitLog()));

    QGridLayout *g = new QGridLayout(this);
    g->setContentsMargins(4, 3, 4, 3);
    g->setHorizontalSpacing(4);
    g->setVerticalSpacing(2);
    int r = 0;
    g->addWidget(l_call, r, 0, 1, 2);
    g->addWidget(l_status, r, 2, 1, 2);
    r++;
    g->addWidget(new QLabel(T("Name:", "Nom :")), r, 0);
    g->addWidget(le_name, r, 1, 1, 3);
    r++;
    g->addWidget(new QLabel(T("Address:", "Adresse :")), r, 0);
    g->addWidget(le_addr, r, 1, 1, 3);
    r++;
    g->addWidget(new QLabel(T("City:", "Localité :")), r, 0);
    g->addWidget(le_city, r, 1, 1, 3);
    r++;
    g->addWidget(new QLabel(T("Country:", "Pays :")), r, 0);
    g->addWidget(le_country, r, 1);
    g->addWidget(new QLabel("Loc:"), r, 2);
    g->addWidget(le_grid, r, 3);
    r++;
    g->addWidget(new QLabel("QSL / e-mail:"), r, 0);
    g->addWidget(le_qsl, r, 1, 1, 3);
    r++;
    QHBoxLayout *hb = new QHBoxLayout();
    hb->setContentsMargins(0, 0, 0, 0);
    hb->setSpacing(4);
    hb->addWidget(pb_qrz);
    hb->addWidget(pb_log);
    g->addLayout(hb, r, 0, 1, 4);
    g->setColumnStretch(1, 1);
    g->setRowStretch(r+1, 1);
    setMinimumWidth(120);

    Clear(settings_->value("User").toString().isEmpty() ? T("QRZ.com: account not set", "QRZ.com : compte non réglé") : QString());
}
HvCallbook::~HvCallbook()
{}
QString HvCallbook::T(const char *en, const char *fr) const
{
    return QString::fromUtf8(s_french ? fr : en);
}
// ON6DP/P -> ON6DP, F/ON6DP -> ON6DP: the longest part
QString HvCallbook::BaseCall(QString c)
{
    c = c.trimmed().toUpper();
    const QStringList parts = c.split('/');
    QString best;
    for (int i = 0; i < parts.size(); ++i)
    {
        if (parts.at(i).size() > best.size()) best = parts.at(i);
    }
    return best;
}
void HvCallbook::Clear(const QString &status)
{
    l_call->setText(wanted_);
    l_status->setText(status);
    le_name->clear();
    le_addr->clear();
    le_city->clear();
    le_country->clear();
    le_grid->clear();
    le_qsl->clear();
}
void HvCallbook::Show(const Rec &r)
{
    if (!r.found)
    {
        Clear(T("not in QRZ.com", "absent de QRZ.com"));
        return;
    }
    l_call->setText(r.call);
    l_status->setText("QRZ.com");
    le_name->setText((r.first+" "+r.last).trimmed());
    le_addr->setText(r.addr1);
    le_city->setText((r.zip+" "+r.addr2).trimmed());
    le_country->setText(r.state.isEmpty() ? r.country : r.state+", "+r.country);
    le_grid->setText(r.grid);
    QString q = r.qslmgr;
    if (!r.email.isEmpty()) q += (q.isEmpty() ? "" : "  -  ")+r.email;
    le_qsl->setText(q);
    le_name->setCursorPosition(0);
    le_addr->setCursorPosition(0);
    le_city->setCursorPosition(0);
    le_country->setCursorPosition(0);
    le_qsl->setCursorPosition(0);
}
void HvCallbook::SetCall(QString c)
{
    QString b = BaseCall(c);
    if (b == wanted_) return;
    wanted_ = b;
    timer_->stop();
    static const QRegularExpression has_digit("[0-9]");
    if (b.size() < 3 || !b.contains(has_digit))
    {
        wanted_.clear();
        Clear(QString());
        return;
    }
    if (cache_.contains(b))
    {
        Show(cache_.value(b));
        return;
    }
    Clear(QString());
    timer_->start(700);	// the call is still being typed
}
void HvCallbook::LookupNow()
{
    if (wanted_.isEmpty() || busy_) return;
    if (cache_.contains(wanted_))
    {
        Show(cache_.value(wanted_));
        return;
    }
    if (settings_->value("User").toString().trimmed().isEmpty() || settings_->value("Password").toString().isEmpty())
    {
        Clear(T("QRZ.com: account not set", "QRZ.com : compte non réglé"));
        return;
    }
    tries_ = 0;
    l_status->setText("...");
    if (key_.isEmpty()) Login();
    else Lookup();
}
void HvCallbook::Login()
{
    busy_ = true;
    QUrlQuery q;
    q.addQueryItem("username", settings_->value("User").toString().trimmed());
    q.addQueryItem("password", QString::fromLatin1(QUrl::toPercentEncoding(settings_->value("Password").toString())));
    q.addQueryItem("agent", "MSDP");
    QNetworkRequest req((QUrl(cb_url)));
    // the account goes in the body of a POST, not in the address
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
    req.setHeader(QNetworkRequest::UserAgentHeader, "MSDP");
    QNetworkReply *reply = net_->post(req, q.toString(QUrl::FullyEncoded).toUtf8());
    QTimer::singleShot(15000, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {OnReply(reply, true);});
}
void HvCallbook::Lookup()
{
    busy_ = true;
    asked_ = wanted_;
    QUrl url(cb_url);
    QUrlQuery q;
    q.addQueryItem("s", key_);
    q.addQueryItem("callsign", asked_);
    url.setQuery(q);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, "MSDP");
    QNetworkReply *reply = net_->get(req);
    QTimer::singleShot(15000, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {OnReply(reply, false);});
}
void HvCallbook::OnReply(QNetworkReply *reply, bool login)
{
    busy_ = false;
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError)
    {
        l_status->setText("QRZ.com: "+reply->errorString().left(40));
        return;
    }
    // <QRZDatabase><Callsign><call>..</call>...</Callsign><Session><Key>..</Key><Error>..</Error></Session>
    QHash<QString, QString> cs, se;
    QXmlStreamReader xml(reply->readAll());
    QString block;
    while (!xml.atEnd())
    {
        xml.readNext();
        if (xml.isStartElement())
        {
            QString n = xml.name().toString();
            if (n == "Callsign" || n == "Session") block = n;
            else if (!block.isEmpty())
            {
                QString v = xml.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
                if (block == "Callsign") cs.insert(n.toLower(), v);
                else se.insert(n.toLower(), v);
            }
        }
        else if (xml.isEndElement())
        {
            QString n = xml.name().toString();
            if (n == "Callsign" || n == "Session") block.clear();
        }
    }
    QString err = se.value("error");
    if (login)
    {
        key_ = se.value("key");
        if (key_.isEmpty())
        {
            l_status->setText("QRZ.com: "+(err.isEmpty() ? T("login refused", "connexion refusée") : err.left(40)));
            return;
        }
        if (!wanted_.isEmpty()) Lookup();
        return;
    }
    if (!cs.isEmpty())
    {
        Rec r;
        r.found = true;
        r.call = cs.value("call", asked_).toUpper();
        r.first = cs.value("fname");
        r.last = cs.value("name");
        r.addr1 = cs.value("addr1");
        r.addr2 = cs.value("addr2");
        r.zip = cs.value("zip");
        r.state = cs.value("state");
        r.country = cs.value("country");
        r.grid = cs.value("grid").toUpper();
        r.email = cs.value("email");
        r.qslmgr = cs.value("qslmgr");
        cache_.insert(asked_, r);
    }
    else if (err.contains("not found", Qt::CaseInsensitive))
    {
        Rec r;
        r.found = false;
        r.call = asked_;
        cache_.insert(asked_, r);
    }
    else if (tries_ == 0 && (err.contains("session", Qt::CaseInsensitive) || err.contains("invalid", Qt::CaseInsensitive)
                             || err.contains("timeout", Qt::CaseInsensitive) || se.value("key").isEmpty()))
    {	// the session has expired: a new one, once
        tries_ = 1;
        key_.clear();
        Login();
        return;
    }
    else
    {
        l_status->setText("QRZ.com: "+(err.isEmpty() ? T("unexpected answer", "réponse inattendue") : err.left(40)));
        return;
    }
    if (asked_ == wanted_) Show(cache_.value(asked_));
    else if (!wanted_.isEmpty()) LookupNow();	// the call changed meanwhile
}
static void cb_adif(QString &out, const char *tag, const QString &v)
{
    QString s = v;
    s.replace("\r", " ").replace("\n", " ");
    s = s.trimmed();
    if (s.isEmpty()) return;
    out.append("<"+QString(tag)+":"+QString::number(s.toUtf8().size())+">"+s);
}
QString HvCallbook::AddToAdif(QString adif)
{
    static const QRegularExpression rx("<CALL:(\\d+)>", QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch m = rx.match(adif);
    if (!m.hasMatch()) return adif;
    QString call = BaseCall(adif.mid(m.capturedEnd(0), m.captured(1).toInt()));
    if (!cache_.contains(call) || !cache_.value(call).found) return adif;
    const Rec r = cache_.value(call);
    QString extra;
    if (!adif.contains("<NAME:", Qt::CaseInsensitive)) cb_adif(extra, "NAME", (r.first+" "+r.last).trimmed());
    if (!adif.contains("<QTH:", Qt::CaseInsensitive)) cb_adif(extra, "QTH", r.addr2);
    if (!adif.contains("<ADDRESS:", Qt::CaseInsensitive)) cb_adif(extra, "ADDRESS", (r.addr1+", "+r.zip+" "+r.addr2).trimmed());
    if (!adif.contains("<STATE:", Qt::CaseInsensitive)) cb_adif(extra, "STATE", r.state);
    if (!adif.contains("<COUNTRY:", Qt::CaseInsensitive)) cb_adif(extra, "COUNTRY", r.country);
    if (!adif.contains("<EMAIL:", Qt::CaseInsensitive)) cb_adif(extra, "EMAIL", r.email);
    if (!adif.contains("<QSL_VIA:", Qt::CaseInsensitive)) cb_adif(extra, "QSL_VIA", r.qslmgr);
    int e = adif.indexOf("<EOR>", 0, Qt::CaseInsensitive);
    if (e < 0 || extra.isEmpty()) return adif;
    return adif.left(e)+extra+adif.mid(e);
}
void HvCallbook::Settings()
{
    QDialog dlg(this);
    dlg.setWindowTitle("MSDP - CallBook QRZ.com");
    QFormLayout *form = new QFormLayout(&dlg);
    QLineEdit *user = new QLineEdit(settings_->value("User").toString());
    QLineEdit *pass = new QLineEdit(settings_->value("Password").toString());
    pass->setEchoMode(QLineEdit::Password);
    user->setMinimumWidth(220);
    form->addRow(T("QRZ.com user (callsign):", "Utilisateur QRZ.com (indicatif) :"), user);
    form->addRow(T("Password:", "Mot de passe :"), pass);
    QLabel *note = new QLabel(T("Name and address need a QRZ.com XML Data subscription.",
                                "Le nom et l'adresse demandent un abonnement XML Data de QRZ.com."));
    note->setWordWrap(true);
    form->addRow(note);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return;
    settings_->setValue("User", user->text().trimmed().toUpper());
    settings_->setValue("Password", pass->text());
    settings_->sync();
    key_.clear();
    cache_.clear();
    QString w = wanted_;
    wanted_.clear();
    Clear(QString());
    if (!w.isEmpty()) SetCall(w);
}

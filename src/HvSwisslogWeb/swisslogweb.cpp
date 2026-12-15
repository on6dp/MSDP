/* MSDP SwisslogWeb
 * ON6DP 2026: logged QSOs sent to SWISSLOG Web.
 * May be used under the terms of the GNU General Public License (GPL)
 */
#include "swisslogweb.h"

#include <QSettings>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <QTimer>
#include <QFile>
#include <QList>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QJsonArray>
#include <QDateTime>
#include <QLineEdit>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>

static const char *const sw_default_url = "https://swisslog.on6dp.be";

static QList<QByteArray> sw_read_lines(const QString &path)
{
    QList<QByteArray> lines;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return lines;
    const QList<QByteArray> all = f.readAll().split('\n');
    f.close();
    for (int i = 0; i < all.size(); ++i)
    {
        QByteArray l = all.at(i).trimmed();
        if (!l.isEmpty()) lines.append(l);
    }
    return lines;
}

SwisslogWeb::SwisslogWeb(QString app_path, bool french, QWidget *parent)
        : QObject(parent)
{
    s_parent = parent;
    s_french = french;
    busy_ = false;
    s_pending_path = app_path+"/settings/ms_swisslogweb_pending.adi";
    settings_ = new QSettings(app_path+"/settings/ms_swisslogweb.ini", QSettings::IniFormat, this);
    net_ = new QNetworkAccessManager(this);
    QTimer::singleShot(20000, this, [this] {Flush();});	// QSOs left waiting by the last session
}
SwisslogWeb::~SwisslogWeb()
{}
QString SwisslogWeb::T(const char *en, const char *fr) const
{
    return QString::fromUtf8(s_french ? fr : en);
}
int SwisslogWeb::Waiting() const
{
    return sw_read_lines(s_pending_path).size();
}
void SwisslogWeb::QueueAdif(QString adif)
{
    const QString now = QDateTime::currentDateTimeUtc().toString("hh:mm:ss");
    if (!settings_->value("Enabled", false).toBool())
    {
        last_status_ = T("%1 UTC: a QSO was logged but sending is switched off", "%1 UTC : un QSO a été enregistré mais l'envoi est désactivé").arg(now);
        emit StatusChanged();
        return;
    }
    last_status_ = T("%1 UTC: QSO received from the log, sending...", "%1 UTC : QSO reçu du log, envoi en cours...").arg(now);
    emit StatusChanged();
    // one record per line in the waiting file
    QByteArray rec = adif.replace("\r", "").replace("\n", " ").trimmed().toUtf8();
    if (rec.isEmpty()) return;
    QFile f(s_pending_path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Append))
    {
        f.write(rec+"\n");
        f.close();
    }
    else
    {
        last_status_ = T("The waiting file cannot be written: %1", "Impossible d'écrire le fichier d'attente : %1").arg(s_pending_path);
        emit StatusChanged();
    }
    Flush();
}
void SwisslogWeb::Flush()
{
    if (busy_ || !settings_->value("Enabled", false).toBool()) return;
    QString key = settings_->value("Key").toString().trimmed();
    QString base = settings_->value("Url", sw_default_url).toString().trimmed();
    while (base.endsWith('/')) base.chop(1);
    if (key.isEmpty() || base.isEmpty())
    {
        last_status_ = T("SWISSLOG Web: address or key missing", "SWISSLOG Web : adresse ou clé manquante");
        emit StatusChanged();
        return;
    }
    QList<QByteArray> lines = sw_read_lines(s_pending_path);
    if (lines.isEmpty())
    {
        QFile::remove(s_pending_path);
        return;
    }
    const int sent = qMin((int)lines.size(), 1000);	// the server takes 1000 QSOs at most
    QNetworkRequest req(QUrl(base+"/api/ext/qso"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "text/plain; charset=utf-8");
    req.setRawHeader("Authorization", "Bearer "+key.toUtf8());
    req.setHeader(QNetworkRequest::UserAgentHeader, "MSDP");
    busy_ = true;
    const QList<QByteArray> batch = lines.mid(0, sent);
    QNetworkReply *reply = net_->post(req, batch.join('\n'));
    QTimer::singleShot(30000, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::finished, this, [this, reply, sent, batch]
            {
                busy_ = false;
                int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
                QString err = reply->errorString();
                reply->deleteLater();
                bool more = false;
                if (code == 200 || code == 422)
                {	// answered: these records are done (added, duplicate or refused for good)
                    QList<QByteArray> rest = sw_read_lines(s_pending_path).mid(sent);
                    if (rest.isEmpty()) QFile::remove(s_pending_path);
                    else
                    {
                        QFile f(s_pending_path);
                        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
                        {
                            f.write(rest.join('\n')+"\n");
                            f.close();
                        }
                        more = true;
                    }
                    last_status_ = T("SWISSLOG Web: %1 added, %2 already there, %3 refused",
                                     "SWISSLOG Web : %1 ajouté(s), %2 déjà présent(s), %3 refusé(s)")
                                   .arg(obj.value("added").toInt()).arg(obj.value("duplicates").toInt())
                                   .arg(obj.value("rejected").toInt());
                    if (obj.value("pending").toInt() > 0)
                        last_status_ += T(" - %1 waiting on the server (no log open there)",
                                          " - %1 en attente sur le serveur (aucun carnet ouvert)").arg(obj.value("pending").toInt());
                    // a refused QSO is not lost: it is kept, with the reason given by the server
                    QString why;
                    const QJsonArray results = obj.value("results").toArray();
                    QFile fr(s_pending_path.left(s_pending_path.size()-11)+"refused.adi"); // ms_swisslogweb_refused.adi
                    for (int i = 0; i < results.size(); ++i)
                    {
                        const QJsonObject e = results.at(i).toObject();
                        if (e.value("status").toString() != "rejected") continue;
                        const int n = e.value("record").toInt()-1;
                        const QString er = e.value("error").toString();
                        if (why.isEmpty()) why = e.value("call").toString()+" : "+er;
                        if (n >= 0 && n < batch.size() && (fr.isOpen() || fr.open(QIODevice::WriteOnly | QIODevice::Append)))
                            fr.write("// "+er.toUtf8()+"\n"+batch.at(n)+"\n");
                    }
                    if (fr.isOpen()) fr.close();
                    if (!why.isEmpty())
                        last_status_ += "\n"+T("Refused: %1 (kept in settings\\ms_swisslogweb_refused.adi)",
                                               "Refusé : %1 (gardé dans settings\\ms_swisslogweb_refused.adi)").arg(why);
                }
                else if (code == 401)
                    last_status_ = T("SWISSLOG Web: the key is refused - the QSO is kept and will be sent later",
                                     "SWISSLOG Web : la clé est refusée - le QSO est gardé et sera envoyé plus tard");
                else
                    last_status_ = T("SWISSLOG Web: not sent (%1) - the QSO is kept and will be sent later",
                                     "SWISSLOG Web : non envoyé (%1) - le QSO est gardé et sera envoyé plus tard")
                                   .arg(code != 0 ? QString::number(code)+" "+obj.value("error").toString() : err);
                emit StatusChanged();
                if (more) Flush();
            });
}
void SwisslogWeb::Exec()
{
    QDialog dlg(s_parent);
    dlg.setWindowTitle("MSDP - SWISSLOG Web");
    QFormLayout *form = new QFormLayout(&dlg);
    QCheckBox *enable = new QCheckBox(T("Send every logged QSO to SWISSLOG Web",
                                        "Envoyer chaque QSO enregistré à SWISSLOG Web"));
    enable->setChecked(settings_->value("Enabled", false).toBool());
    QLineEdit *url = new QLineEdit(settings_->value("Url", sw_default_url).toString());
    QLineEdit *key = new QLineEdit(settings_->value("Key").toString());
    key->setEchoMode(QLineEdit::Password);
    key->setMinimumWidth(320);
    key->setToolTip(T("In SWISSLOG Web: File > External programs (API)... > Create the key",
                      "Dans SWISSLOG Web : Fichier > Programmes externes (API)... > Créer la clé"));
    QPushButton *test = new QPushButton(T("Test the key", "Tester la clé"));
    QLabel *result = new QLabel();
    result->setWordWrap(true);
    QLabel *state = new QLabel();
    state->setWordWrap(true);
    form->addRow(enable);
    form->addRow(T("Address:", "Adresse :"), url);
    form->addRow(T("Key:", "Clé :"), key);
    form->addRow(test, result);
    form->addRow(state);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    auto show_state = [this, state]()
                      {
                          QString t = T("QSOs waiting to be sent: %1", "QSO en attente d'envoi : %1").arg(Waiting());
                          if (!last_status_.isEmpty()) t += "\n"+last_status_;
                          state->setText(t);
                      };
    show_state();
    QMetaObject::Connection shown = connect(this, &SwisslogWeb::StatusChanged, &dlg, show_state);
    QDialog *pdlg = &dlg;
    connect(test, &QPushButton::clicked, &dlg, [this, url, key, result, pdlg]()
            {
                QString base = url->text().trimmed();
                while (base.endsWith('/')) base.chop(1);
                QNetworkRequest req(QUrl(base+"/api/ext/ping"));
                req.setRawHeader("Authorization", "Bearer "+key->text().trimmed().toUtf8());
                req.setHeader(QNetworkRequest::UserAgentHeader, "MSDP");
                result->setText("...");
                QNetworkReply *reply = net_->get(req);
                QTimer::singleShot(15000, reply, &QNetworkReply::abort);
                connect(reply, &QNetworkReply::finished, pdlg, [this, reply, result]()
                        {
                            int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                            QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
                            if (code == 200 && obj.value("ok").toBool())
                                result->setText(T("OK - log %1, SWISSLOG Web %2", "OK - carnet %1, SWISSLOG Web %2")
                                                .arg(obj.value("carnet").toString(), obj.value("version").toString()));
                            else if (code == 401) result->setText(T("The key is refused", "La clé est refusée"));
                            else result->setText(T("No answer (%1)", "Pas de réponse (%1)")
                                                     .arg(code != 0 ? QString::number(code) : reply->errorString()));
                            reply->deleteLater();
                        });
            });
    int res = dlg.exec();
    disconnect(shown);
    if (res != QDialog::Accepted) return;
    settings_->setValue("Enabled", enable->isChecked());
    settings_->setValue("Url", url->text().trimmed());
    settings_->setValue("Key", key->text().trimmed());
    settings_->sync();
    Flush();
}

/* MSDP SwisslogWeb
 * ON6DP 2026: logged QSOs sent to SWISSLOG Web (POST <address>/api/ext/qso, ADIF).
 * May be used under the terms of the GNU General Public License (GPL)
 *
 * Every logged QSO is first written to a small waiting file, then the whole file
 * is posted; it is emptied only when the server has answered, so a QSO made
 * without Internet goes out with the next one. Same function as in JTDX-ON.
 */
#ifndef SWISSLOGWEB_H
#define SWISSLOGWEB_H

#include <QObject>
#include <QString>
#include <QByteArray>

class QSettings;
class QNetworkAccessManager;
class QWidget;

class SwisslogWeb : public QObject
{
    Q_OBJECT
public:
    SwisslogWeb(QString app_path, bool french, QWidget *parent);
    ~SwisslogWeb();

public slots:
    void QueueAdif(QString);    // one ADIF record, as HvLogW makes it for a logged QSO
    void Exec();                // settings

private:
    QString T(const char *en, const char *fr) const;
    void Flush();
    int Waiting() const;

    QWidget *s_parent;
    bool s_french;
    QString s_pending_path;
    QSettings *settings_;
    QNetworkAccessManager *net_;
    bool busy_;
    QString last_status_;

signals:
    void StatusChanged();
};
#endif

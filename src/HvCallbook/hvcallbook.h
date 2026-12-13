/* MSDP HvCallbook
 * ON6DP 2026: callbook panel (name, address, locator... of the station in "TO RADIO"),
 * filled from the QRZ.com XML service, as SWISSLOG Web does.
 * May be used under the terms of the GNU General Public License (GPL)
 */
#ifndef HVCALLBOOK_H
#define HVCALLBOOK_H

#include <QFrame>
#include <QString>
#include <QHash>

class QSettings;
class QNetworkAccessManager;
class QNetworkReply;
class QTimer;
class QLabel;
class QLineEdit;

class HvCallbook : public QFrame
{
    Q_OBJECT
public:
    HvCallbook(QString app_path, bool french, QWidget *parent = 0);
    ~HvCallbook();
    // the ADIF record of a logged QSO, with the callbook fields of its CALL added
    QString AddToAdif(QString adif);

public slots:
    void SetCall(QString);      // the call typed or clicked into "TO RADIO"
    void Settings();            // QRZ.com account

signals:
    void EmitLog();             // the "Log" button

private slots:
    void LookupNow();

private:
    struct Rec
    {
        bool found;
        QString call, first, last, addr1, addr2, zip, state, country, grid, email, qslmgr;
    };
    QString T(const char *en, const char *fr) const;
    static QString BaseCall(QString);
    void Show(const Rec &);
    void Clear(const QString &status);
    void Login();
    void Lookup();
    void OnReply(QNetworkReply *, bool login);

    bool s_french;
    QSettings *settings_;
    QNetworkAccessManager *net_;
    QTimer *timer_;
    QString wanted_;            // call to look up (base call)
    QString asked_;             // call of the request in flight
    QString key_;               // QRZ session key
    bool busy_;
    int tries_;
    QHash<QString, Rec> cache_;

    QLabel *l_call;
    QLabel *l_status;
    QLineEdit *le_name;
    QLineEdit *le_addr;
    QLineEdit *le_city;
    QLineEdit *le_country;
    QLineEdit *le_grid;
    QLineEdit *le_qsl;
};
#endif

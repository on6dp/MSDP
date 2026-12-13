/* MSDP ScoreBoard
 * ON6DP 2026: live contest score, posted to an online scoreboard.
 * May be used under the terms of the GNU General Public License (GPL)
 *
 * MSDP keeps a small contest log of its own (QSOs logged inside the contest
 * period), scores it and posts the result every few minutes as a
 * "dynamicresults" XML document, the format contest loggers such as N1MM+
 * send to the Contest Online ScoreBoard (https://contestonlinescore.com/post/).
 * No contest logger is needed beside MSDP. Same function as in JTDX-ON.
 */
#ifndef SCOREBOARD_H
#define SCOREBOARD_H

#include <QObject>
#include <QList>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QByteArray>

class QSettings;
class QNetworkAccessManager;
class QNetworkReply;
class QTimer;
class QWidget;

class ScoreBoard : public QObject
{
    Q_OBJECT
public:
    ScoreBoard(QString app_path, bool french, QWidget *parent);
    ~ScoreBoard();

public slots:
    // a QSO went into the log: the log row of HvLogW, own call and own locator
    void LoggedQso(QStringList, QString, QString);
    void Exec();

private:
    // how a contest is scored: built in for the first three, set by the user for Generic
    enum Kind {Dist3000, ArrlDigi, CqVhf, Generic};
    enum MultType {NoMult, Country, GridField, Grid4};

    struct QSO
    {
        QString call, grid, band, mode, country;
        QDateTime time;     // UTC
        int points;         // filled by score()
        bool dupe;          // filled by score()
    };
    struct BandMode         // one breakdown row
    {
        QString band, mode;
        int qsos;
        int points;
        int mults;
    };
    struct Result
    {
        QList<BandMode> rows;
        int qsos;
        int dupes;
        int points;
        int mults;
        qint64 score;
    };

    QString T(const char *en, const char *fr) const;
    void read_settings();
    void write_settings() const;
    void load_log();
    void save_log() const;
    bool in_period(const QDateTime &utc) const;
    Result score();
    QString mult_id() const;    // scoreboard multiplier name
    int kind() const;
    int eff_mult_type() const;
    QString summary(const Result &) const;
    QByteArray xml(const Result &) const;
    void post(bool manual);
    void on_reply(QNetworkReply *);
    void arm_timer();

    QWidget *s_parent;
    bool s_french;
    QString s_log_path;
    QSettings *settings_;
    QNetworkAccessManager *network_manager_;
    QTimer *timer_;
    QNetworkReply *pending_;
    QList<QSO> log_;
    QString last_status_;

    bool enabled_;
    QString url_;
    QString user_;
    QString password_;
    int interval_min_;

    QString contest_id_;
    int preset_;            // index in the contest table of scoreboard.cpp
    int points_per_qso_;
    int mult_type_;
    bool mult_per_band_;
    bool dupe_per_mode_;
    QDateTime start_;       // UTC
    QDateTime end_;         // UTC

    QString my_call_;
    QString my_grid_;
    QString power_;         // HIGH, LOW, QRP
    bool assisted_;
    QString club_;

signals:
    void StatusChanged();
};
#endif

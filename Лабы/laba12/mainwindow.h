#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QHash>
#include <QHostAddress>
#include <QWidget>

class UdpChat;
class QLineEdit;
class QSpinBox;
class QPushButton;
class QCheckBox;
class QLabel;
class QListWidget;
class QTextEdit;
class QPlainTextEdit;
class QTimer;
class QVBoxLayout;

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;
private slots:
    void startNetwork();
    void stopNetwork();
    void discoverPeers();
    void sendText();
    void selectPeer();
    void checkPendingAcks();

   void onMessageReceived(const QString &fromName, const QString &text,
                          const QHostAddress &sender, quint16 senderPort,
                          const QString &messageId);
   void onPeerFound(const QString &id, const QString &name,
                    const QHostAddress &address, quint16 port);
   void onPeerLeft(const QString &id, const QString &name);
   void onDeliveryConfirmed(const QString &messageId);

private:
    struct Peer
    {
        QString name;
        QHostAddress address;
        quint16 port = 0;
    };

   void setupUi();
   void log(const QString &line);
   void setRunningUi(bool running);

   UdpChat *m_chat = nullptr;

   QLineEdit *m_nameEdit = nullptr;
   QSpinBox *m_portSpin = nullptr;
   QPushButton *m_startBtn = nullptr;
   QPushButton *m_stopBtn = nullptr;
   QLabel *m_addressLabel = nullptr;

   QTextEdit *m_incoming = nullptr;
   QTextEdit *m_outgoing = nullptr;
   QListWidget *m_peers = nullptr;
   QPushButton *m_discoverBtn = nullptr;

   QLineEdit *m_targetAddress = nullptr;
   QSpinBox *m_targetPort = nullptr;
   QLineEdit *m_messageEdit = nullptr;
   QPushButton *m_sendBtn = nullptr;
   QCheckBox *m_ackCheck = nullptr;
   QLabel *m_status = nullptr;
   QPlainTextEdit *m_log = nullptr;
   QVBoxLayout *m_rootLayout = nullptr;

   QHash<QString, Peer> m_peerById;
   QHash<QString, qint64> m_pendingAcks;
   QTimer *m_ackTimer = nullptr;
};
#endif // MAINWINDOW_H

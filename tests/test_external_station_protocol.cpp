#include <QtTest>

#include <QHostAddress>
#include <QSignalSpy>
#include <QUdpSocket>

#include "Network/MessageClient.hpp"
#include "Network/NetworkMessage.hpp"
#include "Network/ExternalDecodePolicy.hpp"
#include "Network/ExternalRxFrequencyPolicy.hpp"
#include "Network/CenteredRxPassbandPolicy.hpp"

class TestExternalStationProtocol final
  : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void initTestCase ()
  {
    qRegisterMetaType<Radio::Frequency> ("Frequency");
  }

  void externalDecodeStationPrepareIsOptional ()
  {
    QUdpSocket server;
    QVERIFY (server.bind (QHostAddress {QHostAddress::LocalHost}, quint16 {0}));
    MessageClient client {
      "WSJT-X", "test", "test", "127.0.0.1", server.localPort (), {}, 1};
    client.enable_external_decodes (true);
    QSignalSpy decode_spy {&client, &MessageClient::external_decode};

    QTRY_VERIFY (server.hasPendingDatagrams ());
    QHostAddress client_address;
    quint16 client_port {0};
    auto heartbeat = readDatagram (server, client_address, client_port);
    NetworkMessage::Reader heartbeat_reader {heartbeat};
    QCOMPARE (heartbeat_reader.type (), NetworkMessage::Heartbeat);

    QByteArray legacy_request;
    NetworkMessage::Builder legacy_out {
      &legacy_request, NetworkMessage::ExternalDecode, "WSJT-X", 3};
    legacy_out << QByteArray {"62e6fc0f-a551-4a62-ac20-b4862ee98014"}
               << QByteArray {"Omnilux test"} << quint64 {14074000}
               << QByteArray {"FT8"} << quint64 {1784642400000}
               << qint32 {-9} << double {.2} << quint32 {1275}
               << QByteArray {"~"} << QByteArray {"CQ W8AAA EN82"}
               << false;
    QCOMPARE (server.writeDatagram (legacy_request, client_address, client_port)
              , qint64 {legacy_request.size ()});
    QTRY_COMPARE (decode_spy.size (), 1);
    auto const legacy_arguments = decode_spy.takeFirst ();
    QCOMPARE (legacy_arguments.at (11).toBool (), false);
    QCOMPARE (legacy_arguments.at (12).toBool (), false);

    QByteArray prepare_request;
    NetworkMessage::Builder prepare_out {
      &prepare_request, NetworkMessage::ExternalDecode, "WSJT-X", 3};
    prepare_out << QByteArray {"31a6deca-dd3f-4394-bca0-30bef65f9593"}
                << QByteArray {"Omnilux test"} << quint64 {14080000}
                << QByteArray {"FT4"} << quint64 {1784642403750}
                << qint32 {-13} << double {-.1} << quint32 {1830}
                << QByteArray {"+"} << QByteArray {"CQ K9BBB EN62"}
                << false << false << true;
    QCOMPARE (server.writeDatagram (prepare_request, client_address, client_port)
              , qint64 {prepare_request.size ()});
    QTRY_COMPARE (decode_spy.size (), 1);
    auto const prepare_arguments = decode_spy.takeFirst ();
    QCOMPARE (prepare_arguments.at (11).toBool (), false);
    QCOMPARE (prepare_arguments.at (12).toBool (), true);
  }

  void existingNativeDecodeAdoptionRequiresUnclaimedRow ()
  {
    using ExternalDecodePolicy::may_adopt_existing_native_row;

    QVERIFY (may_adopt_existing_native_row (true, false, false));
    QVERIFY (!may_adopt_existing_native_row (false, false, false));
    QVERIFY (!may_adopt_existing_native_row (true, true, false));
    QVERIFY (!may_adopt_existing_native_row (true, false, true));
  }

  void externalModeSwitchPreservesOperatorPreferences ()
  {
    using ExternalDecodePolicy::may_restore_operator_mode_preferences;

    QVERIFY (may_restore_operator_mode_preferences (false));
    QVERIFY (!may_restore_operator_mode_preferences (true));
  }

  void externalReceiveOffsetUsesTargetModeRange ()
  {
    using ExternalDecodePolicy::receive_offset_is_valid_for_mode;

    QVERIFY (receive_offset_is_valid_for_mode ("JT65", 202));
    QVERIFY (receive_offset_is_valid_for_mode ("JT65", 5000));
    QVERIFY (!receive_offset_is_valid_for_mode ("JT65", 199));
    QVERIFY (!receive_offset_is_valid_for_mode ("JT65", 5001));
    QVERIFY (receive_offset_is_valid_for_mode ("MSK144", 1400));
    QVERIFY (receive_offset_is_valid_for_mode ("MSK144", 1600));
    QVERIFY (!receive_offset_is_valid_for_mode ("MSK144", 1399));
    QVERIFY (!receive_offset_is_valid_for_mode ("MSK144", 1601));
  }

  void externalRxFrequencyPolicyIsPassiveAndContextBound ()
  {
    using ExternalRxFrequencyPolicy::context_matches;
    using ExternalRxFrequencyPolicy::offset_is_in_range;
    using ExternalRxFrequencyPolicy::station_is_safe;

    QVERIFY (context_matches (14074000, "FT8", 14074000, "FT8"));
    QVERIFY (!context_matches (14074000, "FT8", 14080000, "FT8"));
    QVERIFY (!context_matches (14074000, "FT8", 14074000, "FT4"));
    QVERIFY (station_is_safe (false, false, false, false));
    QVERIFY (!station_is_safe (true, false, false, false));
    QVERIFY (!station_is_safe (false, true, false, false));
    QVERIFY (!station_is_safe (false, false, true, false));
    QVERIFY (!station_is_safe (false, false, false, true));
    QVERIFY (offset_is_in_range (1644, 200, 5000));
    QVERIFY (!offset_is_in_range (199, 200, 5000));
    QVERIFY (!offset_is_in_range (5001, 200, 5000));
  }

  void externalRxFrequencyUsesTrustedLocalPath ()
  {
    QCOMPARE (static_cast<int> (NetworkMessage::ExternalRxFrequency), 24);

    QUdpSocket server;
    QVERIFY (server.bind (QHostAddress {QHostAddress::LocalHost}, quint16 {0}));
    MessageClient client {
      "WSJT-X", "test", "test", "127.0.0.1", server.localPort (), {}, 1};
    client.enable_external_decodes (true);
    QSignalSpy frequency_spy {&client, &MessageClient::external_rx_frequency};

    QTRY_VERIFY (server.hasPendingDatagrams ());
    QHostAddress client_address;
    quint16 client_port {0};
    auto heartbeat = readDatagram (server, client_address, client_port);
    NetworkMessage::Reader heartbeat_reader {heartbeat};
    QCOMPARE (heartbeat_reader.type (), NetworkMessage::Heartbeat);

    QByteArray request;
    NetworkMessage::Builder out {
      &request, NetworkMessage::ExternalRxFrequency, "WSJT-X", 3};
    out << quint64 {14074000} << QByteArray {"FT8"} << quint32 {1644};
    QCOMPARE (server.writeDatagram (request, client_address, client_port)
              , qint64 {request.size ()});

    QTRY_COMPARE (frequency_spy.size (), 1);
    auto const arguments = frequency_spy.takeFirst ();
    QCOMPARE (arguments.at (0).toULongLong (), qulonglong {14074000});
    QCOMPARE (arguments.at (1).toString (), QString {"FT8"});
    QCOMPARE (arguments.at (2).toUInt (), quint32 {1644});

    client.enable (true);
    client.enable_external_decodes (false);
    QByteArray disabled_request;
    NetworkMessage::Builder disabled_out {
      &disabled_request, NetworkMessage::ExternalRxFrequency, "WSJT-X", 3};
    disabled_out << quint64 {14074000} << QByteArray {"FT8"} << quint32 {1700};
    QCOMPARE (server.writeDatagram (
                disabled_request, client_address, client_port)
              , qint64 {disabled_request.size ()});
    QTest::qWait (50);
    QCOMPARE (frequency_spy.size (), 0);
  }

  void centeredRxPassbandPolicyPreservesAbsoluteTarget ()
  {
    using CenteredRxPassbandPolicy::Plan;
    using CenteredRxPassbandPolicy::make_plan;
    using CenteredRxPassbandPolicy::realized_df;
    using CenteredRxPassbandPolicy::station_is_ready;

    Plan plan;
    QVERIFY (make_plan (14074000, 14076300, 1500, 200, 5000, &plan));
    QCOMPARE (plan.target_frequency, quint64 {14076300});
    QCOMPARE (plan.rx_dial_frequency, quint64 {14074800});
    QCOMPARE (plan.rx_df, quint32 {1500});
    QCOMPARE (plan.rx_dial_frequency + plan.rx_df, plan.target_frequency);

    quint32 realized {0};
    QVERIFY (realized_df (plan.target_frequency, 14074810, 200, 5000, &realized));
    QCOMPARE (realized, quint32 {1490});
    QVERIFY (!make_plan (14074000, 14100000, 1500, 200, 5000, &plan));
    QVERIFY (!make_plan (14074000, 14076300, 199, 200, 5000, &plan));
    QVERIFY (station_is_ready (true, true, true, true, 14074000));
    QVERIFY (!station_is_ready (true, true, true, false, 14074000));
    QVERIFY (!station_is_ready (true, true, true, true, 0));
  }

  void centeredRxPassbandAndAckUseTrustedLocalWirePath ()
  {
    QCOMPARE (static_cast<int> (NetworkMessage::ExternalRxPassband), 27);
    QCOMPARE (static_cast<int> (NetworkMessage::ExternalRxPassbandAck), 28);

    QUdpSocket server;
    QVERIFY (server.bind (QHostAddress {QHostAddress::LocalHost}, quint16 {0}));
    MessageClient client {
      "WSJT-X", "test", "test", "127.0.0.1", server.localPort (), {}, 1};
    client.enable_external_decodes (true);
    QSignalSpy passband_spy {&client, &MessageClient::external_rx_passband};

    QTRY_VERIFY (server.hasPendingDatagrams ());
    QHostAddress client_address;
    quint16 client_port {0};
    auto heartbeat = readDatagram (server, client_address, client_port);
    NetworkMessage::Reader heartbeat_reader {heartbeat};
    QCOMPARE (heartbeat_reader.type (), NetworkMessage::Heartbeat);

    QByteArray request;
    NetworkMessage::Builder out {
      &request, NetworkMessage::ExternalRxPassband, "WSJT-X", 3};
    out << QByteArray {"center-rx-1"} << quint64 {14074000}
        << QByteArray {"FT8"} << quint64 {14076300} << quint32 {1500};
    QCOMPARE (server.writeDatagram (request, client_address, client_port)
              , qint64 {request.size ()});

    QTRY_COMPARE (passband_spy.size (), 1);
    auto const arguments = passband_spy.takeFirst ();
    QCOMPARE (arguments.at (0).toString (), QString {"center-rx-1"});
    QCOMPARE (arguments.at (1).toULongLong (), qulonglong {14074000});
    QCOMPARE (arguments.at (2).toString (), QString {"FT8"});
    QCOMPARE (arguments.at (3).toULongLong (), qulonglong {14076300});
    QCOMPARE (arguments.at (4).toUInt (), quint32 {1500});

    client.external_rx_passband_ack (
      "center-rx-1", true, {}, 14074800, "FT8", 1500, 14074000);
    QTRY_VERIFY (server.hasPendingDatagrams ());
    QHostAddress ack_sender;
    quint16 ack_port {0};
    auto ack = readDatagram (server, ack_sender, ack_port);
    NetworkMessage::Reader ack_reader {ack};
    QCOMPARE (ack_reader.type (), NetworkMessage::ExternalRxPassbandAck);
    QCOMPARE (ack_reader.id (), QString {"WSJT-X"});
    QByteArray action_id;
    bool accepted {false};
    QByteArray reason;
    quint64 applied_rx_dial {0};
    QByteArray protocol_mode;
    quint32 applied_rx_df {0};
    quint64 preserved_tx_dial {0};
    ack_reader >> action_id >> accepted >> reason >> applied_rx_dial
               >> protocol_mode >> applied_rx_df >> preserved_tx_dial;
    QCOMPARE (ack_reader.status (), QDataStream::Ok);
    QCOMPARE (action_id, QByteArray {"center-rx-1"});
    QCOMPARE (accepted, true);
    QCOMPARE (applied_rx_dial, quint64 {14074800});
    QCOMPARE (protocol_mode, QByteArray {"FT8"});
    QCOMPARE (applied_rx_df, quint32 {1500});
    QCOMPARE (preserved_tx_dial, quint64 {14074000});
  }

  void externalTxPlanAndAckWireOrder ()
  {
    QCOMPARE (static_cast<int> (NetworkMessage::ExternalTxPlan), 19);
    QCOMPARE (static_cast<int> (NetworkMessage::ExternalTxPlanAck), 20);

    QUdpSocket server;
    QVERIFY (server.bind (QHostAddress {QHostAddress::LocalHost}, quint16 {0}));
    MessageClient client {
      "WSJT-X", "test", "test", "127.0.0.1", server.localPort (), {}, 1};
    client.enable_external_decodes (true);
    QSignalSpy plan_spy {&client, &MessageClient::external_tx_plan};

    QTRY_VERIFY (server.hasPendingDatagrams ());
    QHostAddress client_address;
    quint16 client_port {0};
    auto heartbeat = readDatagram (server, client_address, client_port);
    NetworkMessage::Reader heartbeat_reader {heartbeat};
    QCOMPARE (heartbeat_reader.type (), NetworkMessage::Heartbeat);

    QByteArray request;
    NetworkMessage::Builder out {
      &request, NetworkMessage::ExternalTxPlan, "WSJT-X", 3};
    out << QByteArray {"af721658-faf6-4fe6-8e89-03cf0ecc84bb"}
        << quint64 {14080000} << QByteArray {"FT4"} << quint32 {1650};
    QCOMPARE (server.writeDatagram (request, client_address, client_port)
              , qint64 {request.size ()});

    QTRY_COMPARE (plan_spy.size (), 1);
    auto const arguments = plan_spy.takeFirst ();
    QCOMPARE (arguments.at (0).toString ()
              , QString {"af721658-faf6-4fe6-8e89-03cf0ecc84bb"});
    QCOMPARE (arguments.at (1).toULongLong (), qulonglong {14080000});
    QCOMPARE (arguments.at (2).toString (), QString {"FT4"});
    QCOMPARE (arguments.at (3).toUInt (), quint32 {1650});

    client.external_tx_plan_ack (
      "af721658-faf6-4fe6-8e89-03cf0ecc84bb", true, {}, 14080000, "FT4"
      , 1830, 1650, true, 14080000);
    QTRY_VERIFY (server.hasPendingDatagrams ());
    QHostAddress ack_sender;
    quint16 ack_port {0};
    auto ack = readDatagram (server, ack_sender, ack_port);
    QCOMPARE (ack_sender, client_address);
    QCOMPARE (ack_port, client_port);

    NetworkMessage::Reader ack_reader {ack};
    QCOMPARE (ack_reader.type (), NetworkMessage::ExternalTxPlanAck);
    QCOMPARE (ack_reader.id (), QString {"WSJT-X"});
    QByteArray action_id;
    bool accepted {false};
    QByteArray reason;
    quint64 dial_frequency {0};
    QByteArray protocol_mode;
    quint32 applied_rx_df {0};
    quint32 applied_tx_df {0};
    bool split {false};
    quint64 tx_dial_frequency {0};
    ack_reader >> action_id >> accepted >> reason >> dial_frequency
               >> protocol_mode >> applied_rx_df >> applied_tx_df >> split
               >> tx_dial_frequency;
    QCOMPARE (ack_reader.status (), QDataStream::Ok);
    QCOMPARE (action_id, QByteArray {"af721658-faf6-4fe6-8e89-03cf0ecc84bb"});
    QCOMPARE (accepted, true);
    QCOMPARE (reason, QByteArray {});
    QCOMPARE (dial_frequency, quint64 {14080000});
    QCOMPARE (protocol_mode, QByteArray {"FT4"});
    QCOMPARE (applied_rx_df, quint32 {1830});
    QCOMPARE (applied_tx_df, quint32 {1650});
    QCOMPARE (split, true);
    QCOMPARE (tx_dial_frequency, quint64 {14080000});
  }

  void externalReplyAckWireOrder ()
  {
    QCOMPARE (static_cast<int> (NetworkMessage::ExternalReplyAck), 21);

    QUdpSocket server;
    QVERIFY (server.bind (QHostAddress {QHostAddress::LocalHost}, quint16 {0}));
    MessageClient client {
      "WSJT-X", "test", "test", "127.0.0.1", server.localPort (), {}, 1};

    QTRY_VERIFY (server.hasPendingDatagrams ());
    QHostAddress client_address;
    quint16 client_port {0};
    auto heartbeat = readDatagram (server, client_address, client_port);
    NetworkMessage::Reader heartbeat_reader {heartbeat};
    QCOMPARE (heartbeat_reader.type (), NetworkMessage::Heartbeat);

    client.external_reply_ack (
      "af721658-faf6-4fe6-8e89-03cf0ecc84bb", true, {}, true, true, true
      , 14080000, "FT4", 1830, 1650);
    QTRY_VERIFY (server.hasPendingDatagrams ());
    QHostAddress ack_sender;
    quint16 ack_port {0};
    auto ack = readDatagram (server, ack_sender, ack_port);
    QCOMPARE (ack_sender, client_address);
    QCOMPARE (ack_port, client_port);

    NetworkMessage::Reader ack_reader {ack};
    QCOMPARE (ack_reader.type (), NetworkMessage::ExternalReplyAck);
    QCOMPARE (ack_reader.id (), QString {"WSJT-X"});
    QByteArray action_id;
    bool accepted {false};
    QByteArray reason;
    bool quick_call_requested {false};
    bool tx_enabled {false};
    bool auto_enabled {false};
    quint64 dial_frequency {0};
    QByteArray protocol_mode;
    quint32 applied_rx_df {0};
    quint32 applied_tx_df {0};
    ack_reader >> action_id >> accepted >> reason >> quick_call_requested
               >> tx_enabled >> auto_enabled >> dial_frequency >> protocol_mode
               >> applied_rx_df >> applied_tx_df;
    QCOMPARE (ack_reader.status (), QDataStream::Ok);
    QCOMPARE (action_id, QByteArray {"af721658-faf6-4fe6-8e89-03cf0ecc84bb"});
    QCOMPARE (accepted, true);
    QCOMPARE (reason, QByteArray {});
    QCOMPARE (quick_call_requested, true);
    QCOMPARE (tx_enabled, true);
    QCOMPARE (auto_enabled, true);
    QCOMPARE (dial_frequency, quint64 {14080000});
    QCOMPARE (protocol_mode, QByteArray {"FT4"});
    QCOMPARE (applied_rx_df, quint32 {1830});
    QCOMPARE (applied_tx_df, quint32 {1650});
  }

  void externalQsoContinuationAndAckWireOrder ()
  {
    QCOMPARE (static_cast<int> (NetworkMessage::ExternalQsoContinuation), 22);
    QCOMPARE (static_cast<int> (NetworkMessage::ExternalQsoContinuationAck), 23);

    QUdpSocket server;
    QVERIFY (server.bind (QHostAddress {QHostAddress::LocalHost}, quint16 {0}));
    MessageClient client {
      "WSJT-X", "test", "test", "127.0.0.1", server.localPort (), {}, 1};
    client.enable_external_decodes (true);
    QSignalSpy continuation_spy {
      &client, &MessageClient::external_qso_continuation};

    QTRY_VERIFY (server.hasPendingDatagrams ());
    QHostAddress client_address;
    quint16 client_port {0};
    auto heartbeat = readDatagram (server, client_address, client_port);
    NetworkMessage::Reader heartbeat_reader {heartbeat};
    QCOMPARE (heartbeat_reader.type (), NetworkMessage::Heartbeat);

    QByteArray request;
    NetworkMessage::Builder out {
      &request, NetworkMessage::ExternalQsoContinuation, "WSJT-X", 3};
    out << QByteArray {"a34cf7d0-8f63-4a93-87e7-924eb650c451"}
        << QByteArray {"Omnilux test"} << quint64 {14074000}
        << QByteArray {"FT8"} << quint64 {1785204000000}
        << qint32 {-16} << double {.4} << quint32 {1264}
        << QByteArray {"~"} << QByteArray {"KG7QVK R7RBE R-20"}
        << false;
    QCOMPARE (server.writeDatagram (request, client_address, client_port)
              , qint64 {request.size ()});

    QTRY_COMPARE (continuation_spy.size (), 1);
    auto const arguments = continuation_spy.takeFirst ();
    QCOMPARE (arguments.at (0).toString ()
              , QString {"a34cf7d0-8f63-4a93-87e7-924eb650c451"});
    QCOMPARE (arguments.at (1).toString (), QString {"Omnilux test"});
    QCOMPARE (arguments.at (2).toULongLong (), qulonglong {14074000});
    QCOMPARE (arguments.at (3).toString (), QString {"FT8"});
    QCOMPARE (arguments.at (4).toULongLong (), qulonglong {1785204000000});
    QCOMPARE (arguments.at (5).toInt (), -16);
    QCOMPARE (arguments.at (6).toDouble (), .4);
    QCOMPARE (arguments.at (7).toUInt (), quint32 {1264});
    QCOMPARE (arguments.at (8).toString (), QString {"~"});
    QCOMPARE (arguments.at (9).toString (), QString {"KG7QVK R7RBE R-20"});
    QCOMPARE (arguments.at (10).toBool (), false);

    client.external_qso_continuation_ack (
      "a34cf7d0-8f63-4a93-87e7-924eb650c451", true, {}
      , 14074000, "FT8", "223930 -16  0.4 1264 ~  KG7QVK R7RBE R-20"
      , true, true, true, true, true, "R7RBE");
    QTRY_VERIFY (server.hasPendingDatagrams ());
    QHostAddress ack_sender;
    quint16 ack_port {0};
    auto ack = readDatagram (server, ack_sender, ack_port);
    QCOMPARE (ack_sender, client_address);
    QCOMPARE (ack_port, client_port);

    NetworkMessage::Reader ack_reader {ack};
    QCOMPARE (ack_reader.type (), NetworkMessage::ExternalQsoContinuationAck);
    QCOMPARE (ack_reader.id (), QString {"WSJT-X"});
    QByteArray action_id;
    bool accepted {false};
    QByteArray reason;
    quint64 dial_frequency {0};
    QByteArray protocol_mode;
    QByteArray canonical_line;
    bool displayed {false};
    bool logged {false};
    bool sequence_advanced {false};
    bool tx_enabled {false};
    bool auto_sequence_enabled {false};
    QByteArray active_dx_call;
    ack_reader >> action_id >> accepted >> reason >> dial_frequency
               >> protocol_mode >> canonical_line >> displayed >> logged
               >> sequence_advanced >> tx_enabled >> auto_sequence_enabled
               >> active_dx_call;
    QCOMPARE (ack_reader.status (), QDataStream::Ok);
    QCOMPARE (action_id, QByteArray {"a34cf7d0-8f63-4a93-87e7-924eb650c451"});
    QCOMPARE (accepted, true);
    QCOMPARE (reason, QByteArray {});
    QCOMPARE (dial_frequency, quint64 {14074000});
    QCOMPARE (protocol_mode, QByteArray {"FT8"});
    QCOMPARE (canonical_line
              , QByteArray {"223930 -16  0.4 1264 ~  KG7QVK R7RBE R-20"});
    QCOMPARE (displayed, true);
    QCOMPARE (logged, true);
    QCOMPARE (sequence_advanced, true);
    QCOMPARE (tx_enabled, true);
    QCOMPARE (auto_sequence_enabled, true);
    QCOMPARE (active_dx_call, QByteArray {"R7RBE"});
  }

  void externalQueueCallerAndAckUseTrustedLocalWirePath ()
  {
    QCOMPARE (static_cast<int> (NetworkMessage::ExternalQueueCaller), 25);
    QCOMPARE (static_cast<int> (NetworkMessage::ExternalQueueCallerAck), 26);

    QUdpSocket server;
    QVERIFY (server.bind (QHostAddress {QHostAddress::LocalHost}, quint16 {0}));
    MessageClient client {
      "WSJT-X", "test", "test", "127.0.0.1", server.localPort (), {}, 1};
    client.enable_external_decodes (true);
    QSignalSpy queue_spy {&client, &MessageClient::external_queue_caller};

    QTRY_VERIFY (server.hasPendingDatagrams ());
    QHostAddress client_address;
    quint16 client_port {0};
    auto heartbeat = readDatagram (server, client_address, client_port);
    NetworkMessage::Reader heartbeat_reader {heartbeat};
    QCOMPARE (heartbeat_reader.type (), NetworkMessage::Heartbeat);

    QByteArray request;
    NetworkMessage::Builder out {
      &request, NetworkMessage::ExternalQueueCaller, "WSJT-X", 3};
    out << QByteArray {"c74f4860-7063-4e90-92ea-685598cb6d67"}
        << QByteArray {"Omnilux GridTracker"} << quint64 {14074000}
        << QByteArray {"FT8"} << quint64 {1785592800000}
        << qint32 {-17} << double {.3} << quint32 {1742}
        << QByteArray {"~"} << QByteArray {"KG7QVK VK3AAA QF22"}
        << false;
    QCOMPARE (server.writeDatagram (request, client_address, client_port)
              , qint64 {request.size ()});

    QTRY_COMPARE (queue_spy.size (), 1);
    auto const arguments = queue_spy.takeFirst ();
    QCOMPARE (arguments.at (0).toString ()
              , QString {"c74f4860-7063-4e90-92ea-685598cb6d67"});
    QCOMPARE (arguments.at (1).toString (), QString {"Omnilux GridTracker"});
    QCOMPARE (arguments.at (2).toULongLong (), qulonglong {14074000});
    QCOMPARE (arguments.at (3).toString (), QString {"FT8"});
    QCOMPARE (arguments.at (4).toULongLong (), qulonglong {1785592800000});
    QCOMPARE (arguments.at (5).toInt (), -17);
    QCOMPARE (arguments.at (6).toDouble (), .3);
    QCOMPARE (arguments.at (7).toUInt (), quint32 {1742});
    QCOMPARE (arguments.at (8).toString (), QString {"~"});
    QCOMPARE (arguments.at (9).toString (), QString {"KG7QVK VK3AAA QF22"});
    QCOMPARE (arguments.at (10).toBool (), false);

    client.external_queue_caller_ack (
      "c74f4860-7063-4e90-92ea-685598cb6d67", true, {}, 14074000, "FT8"
      , "100000 -17  0.3 1742 ~  KG7QVK VK3AAA QF22"
      , true, true, "VK3AAA", 3);
    QTRY_VERIFY (server.hasPendingDatagrams ());
    QHostAddress ack_sender;
    quint16 ack_port {0};
    auto ack = readDatagram (server, ack_sender, ack_port);
    QCOMPARE (ack_sender, client_address);
    QCOMPARE (ack_port, client_port);

    NetworkMessage::Reader ack_reader {ack};
    QCOMPARE (ack_reader.type (), NetworkMessage::ExternalQueueCallerAck);
    QCOMPARE (ack_reader.id (), QString {"WSJT-X"});
    QByteArray action_id;
    bool accepted {false};
    QByteArray reason;
    quint64 dial_frequency {0};
    QByteArray protocol_mode;
    QByteArray canonical_line;
    bool displayed {false};
    bool logged {false};
    QByteArray callsign;
    quint32 waiting_count {0};
    ack_reader >> action_id >> accepted >> reason >> dial_frequency
               >> protocol_mode >> canonical_line >> displayed >> logged
               >> callsign >> waiting_count;
    QCOMPARE (ack_reader.status (), QDataStream::Ok);
    QCOMPARE (action_id
              , QByteArray {"c74f4860-7063-4e90-92ea-685598cb6d67"});
    QCOMPARE (accepted, true);
    QCOMPARE (reason, QByteArray {});
    QCOMPARE (dial_frequency, quint64 {14074000});
    QCOMPARE (protocol_mode, QByteArray {"FT8"});
    QCOMPARE (canonical_line
              , QByteArray {"100000 -17  0.3 1742 ~  KG7QVK VK3AAA QF22"});
    QCOMPARE (displayed, true);
    QCOMPARE (logged, true);
    QCOMPARE (callsign, QByteArray {"VK3AAA"});
    QCOMPARE (waiting_count, quint32 {3});

    client.enable (true);
    client.enable_external_decodes (false);
    QCOMPARE (server.writeDatagram (request, client_address, client_port)
              , qint64 {request.size ()});
    QTest::qWait (50);
    QCOMPARE (queue_spy.size (), 0);
  }

private:
  static QByteArray readDatagram (QUdpSocket& socket, QHostAddress& sender
                                  , quint16& sender_port)
  {
    QByteArray result;
    result.resize (static_cast<int> (socket.pendingDatagramSize ()));
    auto const bytes = socket.readDatagram (
      result.data (), result.size (), &sender, &sender_port);
    if (bytes < 0) return {};
    result.resize (static_cast<int> (bytes));
    return result;
  }
};

QTEST_MAIN (TestExternalStationProtocol)

#include "test_external_station_protocol.moc"

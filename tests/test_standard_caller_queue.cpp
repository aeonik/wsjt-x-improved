#include <QtTest>

#include <QBrush>
#include <QFont>
#include <QSignalSpy>

#include "models/StandardCallerQueueModel.hpp"

namespace
{
  StandardCallerReplyEligibility eligibleReply ()
  {
    StandardCallerReplyEligibility eligibility;
    eligibility.ordinary_ft8 = true;
    eligibility.queue_enabled = true;
    eligibility.active_local_cq_run = true;
    eligibility.valid_standard_message = true;
    eligibility.addressed_to_us = true;
    eligibility.initial_cq_response = true;
    return eligibility;
  }

  QDateTime heardTime (int seconds = 0)
  {
    return QDateTime {QDate {2026, 7, 20}, QTime {12, 0, seconds}, Qt::UTC};
  }

  QueuedCaller caller (QString const& callsign, QString const& grid = "EN82",
                       int snr = -10, int df = 1000, int heard_second = 0,
                       int distance_km = 0)
  {
    QueuedCaller result;
    result.callsign = callsign;
    result.grid = grid;
    result.raw_message = QString {"KG7QVK %1 %2"}.arg (callsign).arg (grid);
    result.snr = snr;
    result.rx_df = df;
    result.distance_km = distance_km;
    result.delta_time = .2f;
    result.caller_tx_even = true;
    result.first_heard_utc = heardTime (heard_second);
    result.last_heard_utc = heardTime (heard_second);
    return result;
  }

  QStringList waitingCallsigns (StandardCallerQueueModel const& model)
  {
    QStringList result;
    for (auto const& item : model.waitingCallers ())
      {
        result.append (item.callsign);
      }
    return result;
  }

  QStringList orderedCallsigns (StandardCallerQueueModel const& model)
  {
    auto result = waitingCallsigns (model);
    if (model.hasActiveCaller ())
      {
        result.prepend (model.activeCaller ()->callsign);
      }
    return result;
  }

  void startCollection (StandardCallerQueueModel& model)
  {
    model.startNewRun ();
    QVERIFY (model.beginReplyCollection ());
  }

  void collect (StandardCallerQueueModel& model, QueuedCaller const& item)
  {
    QVERIFY (StandardCallerQueueModel::CandidateDisposition::Collected
             == model.collectCandidate (item, eligibleReply ()));
  }
}

class TestStandardCallerQueue final
  : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void eligibilityPolicy_data ()
  {
    QTest::addColumn<int> ("false_field");
    QTest::addColumn<bool> ("expected");
    QTest::newRow ("eligible") << -1 << true;
    QTest::newRow ("not ordinary FT8") << 0 << false;
    QTest::newRow ("queue disabled") << 1 << false;
    QTest::newRow ("no active local CQ run") << 2 << false;
    QTest::newRow ("invalid or non-standard message") << 3 << false;
    QTest::newRow ("addressed to another station") << 4 << false;
    QTest::newRow ("CQ or non-initial message") << 5 << false;
  }

  void eligibilityPolicy ()
  {
    QFETCH (int, false_field);
    QFETCH (bool, expected);
    auto eligibility = eligibleReply ();
    switch (false_field)
      {
      case 0: eligibility.ordinary_ft8 = false; break;
      case 1: eligibility.queue_enabled = false; break;
      case 2: eligibility.active_local_cq_run = false; break;
      case 3: eligibility.valid_standard_message = false; break;
      case 4: eligibility.addressed_to_us = false; break;
      case 5: eligibility.initial_cq_response = false; break;
      }
    QCOMPARE (isEligibleStandardCallerReply (eligibility), expected);
  }

  void candidatesRequireAnAssociatedCollection ()
  {
    StandardCallerQueueModel model;
    QVERIFY (StandardCallerQueueModel::CandidateDisposition::Ineligible
             == model.collectCandidate (caller ("W8AAA"), eligibleReply ()));

    QVERIFY (model.beginReplyCollection ());
    auto outside_cq_run = eligibleReply ();
    outside_cq_run.active_local_cq_run = false;
    QVERIFY (StandardCallerQueueModel::CandidateDisposition::Ineligible
             == model.collectCandidate (caller ("W8AAA"), outside_cq_run));
    auto const batch = model.commitReplyBatch (true, true);
    QCOMPARE (batch.added, 0);
    QCOMPARE (model.rowCount (), 0);
    QVERIFY (StandardCallerQueueModel::State::Idle == model.state ());
  }

  void decodeBatchIsStableAndDisplayed ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA", "EN81", -12, 742));
    collect (model, caller ("K9BBB", "EN62", -18, 1310));
    collect (model, caller ("N4CCC", "EM73", -7, 2184));

    // Collection never changes QSO/model state while decoder lines remain.
    QCOMPARE (model.rowCount (), 0);
    QVERIFY (StandardCallerQueueModel::State::CollectingReplies == model.state ());
    QVERIFY (model.isCollectingReplies ());

    auto const batch = model.commitReplyBatch (false, true);
    QCOMPARE (batch.added, 3);
    QCOMPARE (batch.updated, 0);
    QCOMPARE (batch.overflow, 0);
    QVERIFY (!batch.activated);
    QVERIFY (batch.waiting_for_selection);
    QCOMPARE (waitingCallsigns (model),
              QStringList ({"W8AAA", "K9BBB", "N4CCC"}));
    QCOMPARE (model.rowCount (), 3);
    QCOMPARE (model.columnCount (), 6);
    QVERIFY (StandardCallerQueueModel::State::WaitingForSelection
             == model.state ());
    QVERIFY (!model.isCollectingReplies ());

    QCOMPARE (model.data (model.index (0, StandardCallerQueueModel::CallsignColumn))
              .toString (), QString {"W8AAA"});
    QCOMPARE (model.data (model.index (0, StandardCallerQueueModel::GridColumn))
              .toString (), QString {"EN81"});
    QCOMPARE (model.data (model.index (0, StandardCallerQueueModel::SnrColumn))
              .toInt (), -12);
    QCOMPARE (model.data (model.index (0, StandardCallerQueueModel::DfColumn))
              .toInt (), 742);
    QCOMPARE (model.data (model.index (0, StandardCallerQueueModel::AgeColumn))
              .toString ().count (':'), 2); // Fixed test timestamp is over an hour old.
    QCOMPARE (model.headerData (0, Qt::Horizontal).toString (),
              QString {"Callsign"});
    QCOMPARE (model.headerData (4, Qt::Horizontal).toString (), QString {"Age"});
    QCOMPARE (model.headerData (5, Qt::Horizontal).toString (), QString {"State"});
    QCOMPARE (model.data (model.index (0, StandardCallerQueueModel::StatusColumn))
              .toString (), QString {"Waiting"});

    auto const typed = model.data (model.index (1, 0),
                                   StandardCallerQueueModel::CallerRole)
      .value<QueuedCaller> ();
    QCOMPARE (typed.callsign, QString {"K9BBB"});
    QCOMPARE (typed.raw_message, QString {"KG7QVK K9BBB EN62"});
    QCOMPARE (typed.rx_df, 1310);
  }

  void replyOrderingMatchesNormalCqSelector_data ()
  {
    QTest::addColumn<int> ("ordering");
    QTest::addColumn<QStringList> ("expected");
    QTest::newRow ("decoder order")
      << static_cast<int> (StandardCallerQueueModel::ReplyOrdering::DecoderOrder)
      << QStringList ({"W8AAA", "K9BBB", "N4CCC"});
    QTest::newRow ("maximum distance")
      << static_cast<int> (StandardCallerQueueModel::ReplyOrdering::MaxDistance)
      << QStringList ({"K9BBB", "N4CCC", "W8AAA"});
    QTest::newRow ("maximum SNR")
      << static_cast<int> (StandardCallerQueueModel::ReplyOrdering::MaxSnr)
      << QStringList ({"N4CCC", "W8AAA", "K9BBB"});
    QTest::newRow ("minimum SNR")
      << static_cast<int> (StandardCallerQueueModel::ReplyOrdering::MinSnr)
      << QStringList ({"K9BBB", "W8AAA", "N4CCC"});
  }

  void replyOrderingMatchesNormalCqSelector ()
  {
    QFETCH (int, ordering);
    QFETCH (QStringList, expected);

    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA", "EN81", -12, 742, 0, 1000));
    collect (model, caller ("K9BBB", "EN62", -18, 1310, 0, 3000));
    collect (model, caller ("N4CCC", "EM73", -7, 2184, 0, 2000));

    auto const batch = model.commitReplyBatch (
        true, true,
        static_cast<StandardCallerQueueModel::ReplyOrdering> (ordering));
    QVERIFY (batch.activated);
    QCOMPARE (orderedCallsigns (model), expected);
  }

  void equalReplyScoresPreserveDecoderOrder ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA", "EN81", -10, 742));
    collect (model, caller ("K9BBB", "EN62", -10, 1310));
    collect (model, caller ("N4CCC", "EM73", -10, 2184));

    model.commitReplyBatch (
        false, true, StandardCallerQueueModel::ReplyOrdering::MaxSnr);
    QCOMPARE (waitingCallsigns (model),
              QStringList ({"W8AAA", "K9BBB", "N4CCC"}));
  }

  void duplicateWithinBatchUsesNewestDecode ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller (" ea8/kg7qvk/p ", "IL18", -20, 400, 0));

    auto newest = caller ("EA8/KG7QVK/P", "IL28", -4, 1600, 15);
    newest.delta_time = -.1f;
    newest.caller_tx_even = false;
    QVERIFY (StandardCallerQueueModel::CandidateDisposition::UpdatedCandidate
             == model.collectCandidate (newest, eligibleReply ()));

    auto const batch = model.commitReplyBatch (false, false);
    QCOMPARE (batch.added, 1);
    QCOMPARE (model.waitingCount (), 1);
    auto const stored = model.waitingCallers ().first ();
    QCOMPARE (stored.callsign, QString {"EA8/KG7QVK/P"});
    QCOMPARE (stored.grid, QString {"IL28"});
    QCOMPARE (stored.snr, -4);
    QCOMPARE (stored.rx_df, 1600);
    QCOMPARE (stored.delta_time, -.1f);
    QVERIFY (!stored.caller_tx_even);
    QCOMPARE (stored.first_heard_utc, heardTime (0));
    QCOMPARE (stored.last_heard_utc, heardTime (15));
  }

  void repeatedWaitingDecodeUpdatesInPlace ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA", "EN81", -12, 742, 0));
    collect (model, caller ("K9BBB", "EN62", -18, 1310, 0));
    model.commitReplyBatch (false, true);

    QVERIFY (model.beginReplyCollection ());
    auto newest = caller (" k9bbb ", "EN63", -5, 1400, 15);
    newest.raw_message = "KG7QVK K9BBB -05";
    collect (model, newest);
    auto const batch = model.commitReplyBatch (false, true);

    QCOMPARE (batch.added, 0);
    QCOMPARE (batch.updated, 1);
    QCOMPARE (model.waitingCount (), 2);
    QCOMPARE (waitingCallsigns (model), QStringList ({"W8AAA", "K9BBB"}));
    auto const updated = model.waitingCallers ().at (1);
    QCOMPARE (updated.grid, QString {"EN63"});
    QCOMPARE (updated.snr, -5);
    QCOMPARE (updated.rx_df, 1400);
    QCOMPARE (updated.raw_message, QString {"KG7QVK K9BBB -05"});
    QCOMPARE (updated.first_heard_utc, heardTime (0));
    QCOMPARE (updated.last_heard_utc, heardTime (15));
  }

  void normalizedFullCallIsTheIdentity ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller (" kg7qvk/p "));
    collect (model, caller ("KG7QVK"));
    QVERIFY (StandardCallerQueueModel::CandidateDisposition::UpdatedCandidate
             == model.collectCandidate (caller ("KG7QVK/P"), eligibleReply ()));
    model.commitReplyBatch (false, false);

    QCOMPARE (waitingCallsigns (model), QStringList ({"KG7QVK/P", "KG7QVK"}));
    QCOMPARE (StandardCallerQueueModel::normalizedCallsign (" ea8/KG7QVK/p "),
              QString {"EA8/KG7QVK/P"});
  }

  void capacityAndOverflowAreReported ()
  {
    StandardCallerQueueModel model {3};
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    collect (model, caller ("N4CCC"));
    collect (model, caller ("W1DDD"));
    collect (model, caller ("W2EEE"));
    auto batch = model.commitReplyBatch (false, true);

    QCOMPARE (model.capacity (), 3);
    QCOMPARE (batch.added, 3);
    QCOMPARE (batch.overflow, 2);
    QCOMPARE (batch.overflow_callsigns, QStringList ({"W1DDD", "W2EEE"}));
    QCOMPARE (waitingCallsigns (model),
              QStringList ({"W8AAA", "K9BBB", "N4CCC"}));

    QVERIFY (model.beginReplyCollection ());
    collect (model, caller ("K9BBB", "EN99", -1, 999));
    collect (model, caller ("W3FFF"));
    batch = model.commitReplyBatch (false, true);
    QCOMPARE (batch.updated, 1);
    QCOMPARE (batch.overflow, 1);
    QCOMPARE (batch.overflow_callsigns, QStringList ({"W3FFF"}));
    QCOMPARE (model.waitingCallers ().at (1).grid, QString {"EN99"});
  }

  void moveRemoveAndClearMaintainModelOrder ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    collect (model, caller ("N4CCC"));
    model.commitReplyBatch (false, true);

    QVERIFY (model.moveToTop (2));
    QCOMPARE (waitingCallsigns (model),
              QStringList ({"N4CCC", "W8AAA", "K9BBB"}));
    QVERIFY (model.moveToTop (" k9bbb "));
    QCOMPARE (waitingCallsigns (model),
              QStringList ({"K9BBB", "N4CCC", "W8AAA"}));

    QSignalSpy count_spy {&model, &StandardCallerQueueModel::waitingCountChanged};
    QVERIFY (StandardCallerQueueModel::RemovalResult::WaitingCallerRemoved
             == model.removeCallerAtRow (1));
    QCOMPARE (waitingCallsigns (model), QStringList ({"K9BBB", "W8AAA"}));
    QCOMPARE (model.rowCount (), 2);
    QCOMPARE (count_spy.count (), 1);
    QCOMPARE (count_spy.takeFirst ().at (0).toInt (), 2);
    QVERIFY (StandardCallerQueueModel::RemovalResult::NotFound
             == model.removeCallsign ("N0NONE"));

    model.clearWaiting ();
    QCOMPARE (model.rowCount (), 0);
    QCOMPARE (model.waitingCount (), 0);
    QVERIFY (StandardCallerQueueModel::State::Idle == model.state ());
  }

  void moveToTopAccountsForActiveDisplayRow ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    collect (model, caller ("N4CCC"));
    collect (model, caller ("W1DDD"));
    model.commitReplyBatch (true, true);

    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QCOMPARE (waitingCallsigns (model),
              QStringList ({"K9BBB", "N4CCC", "W1DDD"}));
    QCOMPARE (model.callerAtRow (3)->callsign, QString {"W1DDD"});

    QVERIFY (model.moveToTop (3));
    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QCOMPARE (waitingCallsigns (model),
              QStringList ({"W1DDD", "K9BBB", "N4CCC"}));
    QCOMPARE (model.callerAtRow (0)->callsign, QString {"W8AAA"});
    QCOMPARE (model.callerAtRow (1)->callsign, QString {"W1DDD"});
    QCOMPARE (model.callerAtRow (2)->callsign, QString {"K9BBB"});
    QCOMPARE (model.callerAtRow (3)->callsign, QString {"N4CCC"});
    QVERIFY (!model.moveToTop (0)); // The active row is never reordered.
  }

  void callFirstActivatesOnlyAfterCommitAndHighlightsActive ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    collect (model, caller ("N4CCC"));
    QVERIFY (!model.hasActiveCaller ());

    auto const batch = model.commitReplyBatch (true, true);
    QVERIFY (batch.activated);
    QVERIFY (!batch.waiting_for_selection);
    QVERIFY (model.hasActiveCaller ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QCOMPARE (waitingCallsigns (model), QStringList ({"K9BBB", "N4CCC"}));
    QCOMPARE (model.rowCount (), 3); // Active is displayed separately at row zero.
    QVERIFY (StandardCallerQueueModel::State::QsoActive == model.state ());
    QVERIFY (model.data (model.index (0, 0),
                         StandardCallerQueueModel::ActiveRole).toBool ());
    QVERIFY (!model.data (model.index (1, 0),
                          StandardCallerQueueModel::ActiveRole).toBool ());
    QVERIFY (model.data (model.index (0, 0), Qt::BackgroundRole)
             .canConvert<QBrush> ());
    QVERIFY (model.data (model.index (0, 0), Qt::FontRole)
             .value<QFont> ().bold ());
    QCOMPARE (model.data (model.index (0, 0), Qt::DisplayRole).toString (),
              QString {"W8AAA"});
    QCOMPARE (model.data (model.index (1, 0), Qt::DisplayRole).toString (),
              QString {"K9BBB"});
  }

  void manualSelectionCanChooseAnyWaitingCaller ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    collect (model, caller ("N4CCC"));
    auto const batch = model.commitReplyBatch (false, true);
    QVERIFY (!batch.activated);
    QVERIFY (batch.waiting_for_selection);

    QVERIFY (model.activateRow (1));
    QCOMPARE (model.activeCaller ()->callsign, QString {"K9BBB"});
    QCOMPARE (waitingCallsigns (model), QStringList ({"W8AAA", "N4CCC"}));
    QCOMPARE (model.data (model.index (0, 0)).toString (), QString {"K9BBB"});
    QVERIFY (!model.activateHead ());
    QVERIFY (!model.activateCallsign ("W8AAA"));

    StandardCallerQueueModel by_call;
    startCollection (by_call);
    collect (by_call, caller ("W8AAA"));
    collect (by_call, caller ("K9BBB"));
    by_call.commitReplyBatch (false, true);
    QVERIFY (by_call.activateCallsign (" k9bbb "));
    QCOMPARE (by_call.activeCaller ()->callsign, QString {"K9BBB"});
  }

  void autoSeqDisabledPreventsInitialActivation ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    auto const batch = model.commitReplyBatch (true, false);
    QVERIFY (!batch.activated);
    QVERIFY (batch.waiting_for_selection);
    QVERIFY (!model.hasActiveCaller ());
    QCOMPARE (model.waitingCount (), 1);
    QVERIFY (StandardCallerQueueModel::State::WaitingForSelection
             == model.state ());
  }

  void activeQsoCollectsLateCallersWithoutChangingActiveState ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA", "EN81", -12, 742));
    collect (model, caller ("K9BBB", "EN62", -18, 1310));
    model.commitReplyBatch (true, true);

    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QCOMPARE (waitingCallsigns (model), QStringList ({"K9BBB"}));
    QVERIFY (model.beginReplyCollection ());
    QVERIFY (model.isCollectingReplies ());
    QVERIFY (StandardCallerQueueModel::State::QsoActive
             == model.workflowState ());

    auto newest = caller ("K9BBB", "EN63", -5, 1400, 15);
    QVERIFY (StandardCallerQueueModel::CandidateDisposition::Collected
             == model.collectCandidate (newest, eligibleReply ()));
    collect (model, caller ("N4CCC", "EM73", -7, 2184, 15));
    QVERIFY (StandardCallerQueueModel::CandidateDisposition::ActiveCaller
             == model.collectCandidate (caller ("W8AAA"), eligibleReply ()));

    auto const batch = model.commitReplyBatch (false, true);
    QCOMPARE (batch.added, 1);
    QCOMPARE (batch.updated, 1);
    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QCOMPARE (waitingCallsigns (model), QStringList ({"K9BBB", "N4CCC"}));
    QCOMPARE (model.waitingCallers ().first ().grid, QString {"EN63"});
    QCOMPARE (model.waitingCallers ().first ().snr, -5);
    QVERIFY (!model.isCollectingReplies ());
    QVERIFY (StandardCallerQueueModel::State::QsoActive == model.state ());
  }

  void explicitCallerCanBeAddedWhileAnotherQueuedQsoIsActive ()
  {
    StandardCallerQueueModel model {2};
    startCollection (model);
    collect (model, caller ("W8AAA", "EN81", -12, 742));
    model.commitReplyBatch (true, true);

    QVERIFY (model.hasActiveCaller ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QVERIFY (StandardCallerQueueModel::CandidateDisposition::Collected
             == model.enqueueCaller (caller ("K9BBB", "EN62", -18, 1310)));
    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QCOMPARE (waitingCallsigns (model), QStringList ({"K9BBB"}));
    QVERIFY (StandardCallerQueueModel::State::QsoActive == model.state ());

    QVERIFY (StandardCallerQueueModel::CandidateDisposition::UpdatedCandidate
             == model.enqueueCaller (caller ("K9BBB", "EN63", -5, 1400, 15)));
    QCOMPARE (model.waitingCallers ().first ().grid, QString {"EN63"});
    QCOMPARE (model.waitingCallers ().first ().snr, -5);
    QVERIFY (StandardCallerQueueModel::CandidateDisposition::ActiveCaller
             == model.enqueueCaller (caller ("W8AAA")));

    QVERIFY (StandardCallerQueueModel::CandidateDisposition::Collected
             == model.enqueueCaller (caller ("N4CCC")));
    QVERIFY (StandardCallerQueueModel::CandidateDisposition::QueueFull
             == model.enqueueCaller (caller ("W1DDD")));
    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QCOMPARE (waitingCallsigns (model), QStringList ({"K9BBB", "N4CCC"}));
  }

  void successiveQueuedQsosAppendLateCallersWithoutReordering ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    model.commitReplyBatch (true, true);

    QVERIFY (model.beginReplyCollection ());
    collect (model, caller ("N4CCC", "EM73", -7, 2184, 15));
    model.commitReplyBatch (false, true);
    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QCOMPARE (waitingCallsigns (model), QStringList ({"K9BBB", "N4CCC"}));

    QVERIFY (model.markAwaitingLoggingCompletion ());
    QVERIFY (!model.completeActiveCaller (false));
    QVERIFY (model.activateHead ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"K9BBB"});

    QVERIFY (model.beginReplyCollection ());
    collect (model, caller ("W1DDD", "FN31", -11, 1650, 30));
    model.commitReplyBatch (false, true);
    QCOMPARE (model.activeCaller ()->callsign, QString {"K9BBB"});
    QCOMPARE (waitingCallsigns (model), QStringList ({"N4CCC", "W1DDD"}));

    QVERIFY (model.markAwaitingLoggingCompletion ());
    QVERIFY (!model.completeActiveCaller (false));
    QVERIFY (model.activateHead ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"N4CCC"});
    QCOMPARE (waitingCallsigns (model), QStringList ({"W1DDD"}));
  }

  void manualSwitchParksAttemptAtTailAndPreservesLatestState ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA", "EN81", -12, 742));
    collect (model, caller ("K9BBB"));
    collect (model, caller ("N4CCC"));
    model.commitReplyBatch (true, true);

    model.noteActiveReportTransmission ();
    model.noteActiveReportTransmission ();
    model.noteActiveReportTransmission ();
    QCOMPARE (model.activeCaller ()->report_transmissions, 3);
    QVERIFY (model.parkActiveCaller (false));
    QVERIFY (!model.hasActiveCaller ());
    QCOMPARE (waitingCallsigns (model),
              QStringList ({"K9BBB", "N4CCC", "W8AAA"}));
    QVERIFY (QueuedCaller::ResumeState::Parked
             == model.waitingCallers ().last ().resume_state);
    QVERIFY (model.waitingCallers ().last ().automatic_selection);
    QCOMPARE (model.waitingCallers ().last ().report_transmissions, 3);
    QVERIFY (model.data (model.index (2, StandardCallerQueueModel::StatusColumn))
             .toString ().contains ("report x3"));

    auto response = caller ("W8AAA", "EN81", -8, 745, 30);
    response.raw_message = "KG7QVK W8AAA R-08";
    QVERIFY (model.refreshCaller (response));
    QCOMPARE (waitingCallsigns (model),
              QStringList ({"K9BBB", "N4CCC", "W8AAA"}));
    QCOMPARE (model.waitingCallers ().last ().raw_message,
              QString {"KG7QVK W8AAA R-08"});
    QCOMPARE (model.waitingCallers ().last ().report_transmissions, 3);

    QVERIFY (model.activateHead ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"K9BBB"});
    QVERIFY (model.markAwaitingLoggingCompletion ());
    QVERIFY (!model.completeActiveCaller (false));
    QVERIFY (model.activateHead ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"N4CCC"});
    QVERIFY (model.markAwaitingLoggingCompletion ());
    QVERIFY (!model.completeActiveCaller (false));
    QVERIFY (model.activateHead ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QCOMPARE (model.activeCaller ()->raw_message,
              QString {"KG7QVK W8AAA R-08"});
  }

  void timedOutAttemptWaitsForFreshDecodeBeforeAutomaticRetry ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    model.commitReplyBatch (true, true);
    model.noteActiveReportTransmission ();
    model.noteActiveReportTransmission ();
    model.noteActiveReportTransmission ();

    QVERIFY (model.parkActiveCaller (true));
    QCOMPARE (waitingCallsigns (model), QStringList ({"K9BBB", "W8AAA"}));
    QVERIFY (QueuedCaller::ResumeState::WaitingToHear
             == model.waitingCallers ().last ().resume_state);
    QVERIFY (!model.waitingCallers ().last ().automatic_selection);

    QVERIFY (model.activateHead ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"K9BBB"});
    QVERIFY (model.markAwaitingLoggingCompletion ());
    QVERIFY (!model.completeActiveCaller (false));
    QCOMPARE (waitingCallsigns (model), QStringList ({"W8AAA"}));
    QVERIFY (!model.activateHead ()); // Do not cycle an unresponsive caller.

    auto response = caller ("W8AAA", "EN82", -6, 1010, 45);
    response.raw_message = "KG7QVK W8AAA -06";
    QVERIFY (model.refreshCaller (response));
    QVERIFY (QueuedCaller::ResumeState::Parked
             == model.waitingCallers ().first ().resume_state);
    QVERIFY (model.waitingCallers ().first ().automatic_selection);
    QCOMPARE (model.waitingCallers ().first ().report_transmissions, 3);
    QVERIFY (model.beginReplyCollection ());
    auto const resumed = model.commitReplyBatch (true, true);
    QVERIFY (resumed.activated);
    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QCOMPARE (model.activeCaller ()->raw_message,
              QString {"KG7QVK W8AAA -06"});
  }

  void lateCallerBatchPreservesLoggingBarrier ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    model.commitReplyBatch (true, true);
    QVERIFY (model.markAwaitingLoggingCompletion ());

    QVERIFY (model.beginReplyCollection ());
    collect (model, caller ("K9BBB"));
    auto const batch = model.commitReplyBatch (false, true);
    QCOMPARE (batch.added, 1);
    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QCOMPARE (waitingCallsigns (model), QStringList ({"K9BBB"}));
    QVERIFY (StandardCallerQueueModel::State::AwaitingLoggingCompletion
             == model.workflowState ());
    QVERIFY (!model.activateHead ());

    QVERIFY (!model.completeActiveCaller (false));
    QVERIFY (!model.hasActiveCaller ());
    QCOMPARE (waitingCallsigns (model), QStringList ({"K9BBB"}));
    QVERIFY (model.activateHead ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"K9BBB"});
  }

  void loggingBoundaryAdvancesExactlyOneCaller ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    collect (model, caller ("N4CCC"));
    model.commitReplyBatch (true, true);

    QVERIFY (model.markAwaitingLoggingCompletion ());
    QVERIFY (StandardCallerQueueModel::State::AwaitingLoggingCompletion
             == model.state ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QVERIFY (!model.activateHead ()); // A log workflow is still outstanding.

    QVERIFY (model.completeActiveCaller (true));
    QCOMPARE (model.activeCaller ()->callsign, QString {"K9BBB"});
    QCOMPARE (waitingCallsigns (model), QStringList ({"N4CCC"}));
    QVERIFY (model.isClosed ("W8AAA"));
    QVERIFY (!model.completeActiveCaller (true)); // Duplicate closure is ignored.
    QCOMPARE (model.activeCaller ()->callsign, QString {"K9BBB"});

    QVERIFY (model.markAwaitingLoggingCompletion ());
    QVERIFY (model.completeActiveCaller (true));
    QCOMPARE (model.activeCaller ()->callsign, QString {"N4CCC"});
    QCOMPARE (model.waitingCount (), 0);

    QVERIFY (model.markAwaitingLoggingCompletion ());
    QVERIFY (!model.completeActiveCaller (true)); // Successful close, no next caller.
    QVERIFY (!model.hasActiveCaller ());
    QVERIFY (model.isEmpty ());
    QVERIFY (StandardCallerQueueModel::State::Idle == model.state ());
  }

  void explicitCompletionThenActivationSelectsExactlyOneNextCaller ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    collect (model, caller ("N4CCC"));
    model.commitReplyBatch (true, true);

    QSignalSpy active_spy {&model,
                           &StandardCallerQueueModel::activeCallerChanged};
    QVERIFY (model.markAwaitingLoggingCompletion ());
    QVERIFY (!model.completeActiveCaller (false));
    QVERIFY (!model.hasActiveCaller ());
    QVERIFY (model.isClosed ("W8AAA"));
    QCOMPARE (waitingCallsigns (model), QStringList ({"K9BBB", "N4CCC"}));
    QVERIFY (StandardCallerQueueModel::State::WaitingForSelection
             == model.workflowState ());

    QVERIFY (model.activateHead ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"K9BBB"});
    QCOMPARE (waitingCallsigns (model), QStringList ({"N4CCC"}));
    QVERIFY (!model.activateHead ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"K9BBB"});
    QCOMPARE (active_spy.count (), 2); // Active->none, then none->K9BBB.
  }

  void pauseIsOrthogonalAndBlocksAutomaticAdvance ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    model.commitReplyBatch (true, true);

    model.setPaused (true);
    QVERIFY (model.isPaused ());
    QVERIFY (StandardCallerQueueModel::State::Paused == model.state ());
    QVERIFY (StandardCallerQueueModel::State::QsoActive == model.workflowState ());
    QVERIFY (model.markAwaitingLoggingCompletion ());
    QVERIFY (StandardCallerQueueModel::State::Paused == model.state ());
    QVERIFY (StandardCallerQueueModel::State::AwaitingLoggingCompletion
             == model.workflowState ());

    QVERIFY (!model.completeActiveCaller (true));
    QVERIFY (!model.hasActiveCaller ());
    QCOMPARE (waitingCallsigns (model), QStringList ({"K9BBB"}));
    QVERIFY (StandardCallerQueueModel::State::Paused == model.state ());
    QVERIFY (StandardCallerQueueModel::State::WaitingForSelection
             == model.workflowState ());

    model.setPaused (false);
    QVERIFY (StandardCallerQueueModel::State::WaitingForSelection
             == model.state ());
    QVERIFY (model.activateHead ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"K9BBB"});
  }

  void pausedCollectionNeverAutoActivates ()
  {
    StandardCallerQueueModel model;
    model.startNewRun ();
    model.setPaused (true);
    QVERIFY (model.beginReplyCollection ());
    collect (model, caller ("W8AAA"));
    auto const batch = model.commitReplyBatch (true, true);
    QVERIFY (!batch.activated);
    QVERIFY (batch.waiting_for_selection);
    QVERIFY (!model.hasActiveCaller ());
    QVERIFY (StandardCallerQueueModel::State::Paused == model.state ());
    QVERIFY (StandardCallerQueueModel::State::WaitingForSelection
             == model.workflowState ());
  }

  void startNewRunClearsStalePause ()
  {
    StandardCallerQueueModel model;
    model.setPaused (true);
    QVERIFY (model.isPaused ());

    model.startNewRun ();
    QVERIFY (!model.isPaused ());
    QVERIFY (StandardCallerQueueModel::State::Idle == model.state ());
    QVERIFY (StandardCallerQueueModel::State::Idle == model.workflowState ());
  }

  void discardPendingBatchPreservesPausedWaitingQueue ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA", "EN81", -12, 742));
    collect (model, caller ("K9BBB", "EN62", -18, 1310));
    model.commitReplyBatch (false, false);
    model.setPaused (true);

    QVERIFY (model.beginReplyCollection ());
    collect (model, caller ("K9BBB", "EN99", -1, 999, 15));
    collect (model, caller ("N4CCC", "EM73", -7, 2184, 15));
    QVERIFY (StandardCallerQueueModel::State::Paused == model.state ());
    QVERIFY (StandardCallerQueueModel::State::CollectingReplies
             == model.workflowState ());

    model.discardReplyBatch ();
    QCOMPARE (waitingCallsigns (model), QStringList ({"W8AAA", "K9BBB"}));
    QCOMPARE (model.waitingCallers ().at (1).grid, QString {"EN62"});
    QCOMPARE (model.waitingCallers ().at (1).snr, -18);
    QCOMPARE (model.waitingCallers ().at (1).rx_df, 1310);
    QVERIFY (model.isPaused ());
    QVERIFY (StandardCallerQueueModel::State::Paused == model.state ());
    QVERIFY (StandardCallerQueueModel::State::WaitingForSelection
             == model.workflowState ());
  }

  void completedAndSkippedCallsStayClosedUntilNewRun ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    model.commitReplyBatch (true, true);

    QVERIFY (model.skipActiveCaller (true));
    QCOMPARE (model.activeCaller ()->callsign, QString {"K9BBB"});
    QVERIFY (model.isClosed ("W8AAA"));
    QVERIFY (!model.skipActiveCaller (true)); // K9BBB closed; no next caller.
    QVERIFY (model.isClosed ("K9BBB"));
    QVERIFY (!model.hasActiveCaller ());

    QVERIFY (model.beginReplyCollection ());
    QVERIFY (StandardCallerQueueModel::CandidateDisposition::ClosedCaller
             == model.collectCandidate (caller ("W8AAA"), eligibleReply ()));
    model.commitReplyBatch (true, true);
    QVERIFY (model.isEmpty ());

    model.startNewRun ();
    QVERIFY (!model.isClosed ("W8AAA"));
    QVERIFY (model.beginReplyCollection ());
    collect (model, caller ("W8AAA"));
    QCOMPARE (model.commitReplyBatch (false, true).added, 1);
  }

  void removingActiveCallerPausesAndPreservesWaiting ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    model.commitReplyBatch (true, true);

    QVERIFY (StandardCallerQueueModel::RemovalResult::ActiveCallerRemoved
             == model.removeCallerAtRow (0));
    QVERIFY (!model.hasActiveCaller ());
    QVERIFY (model.isPaused ());
    QVERIFY (model.isClosed ("W8AAA"));
    QCOMPARE (waitingCallsigns (model), QStringList ({"K9BBB"}));
    QCOMPARE (model.rowCount (), 1);
    QVERIFY (StandardCallerQueueModel::State::Paused == model.state ());

    QVERIFY (StandardCallerQueueModel::RemovalResult::WaitingCallerRemoved
             == model.removeCallsign ("K9BBB"));
    QCOMPARE (model.rowCount (), 0);
    QVERIFY (StandardCallerQueueModel::State::Paused == model.state ());
    QVERIFY (StandardCallerQueueModel::State::Idle == model.workflowState ());
  }

  void clearWaitingPreservesActiveCallerAndQsoState ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    collect (model, caller ("N4CCC"));
    model.commitReplyBatch (true, true);

    QSignalSpy active_spy {&model,
                           &StandardCallerQueueModel::activeCallerChanged};
    QSignalSpy count_spy {&model,
                          &StandardCallerQueueModel::waitingCountChanged};
    model.clearWaiting ();

    QVERIFY (model.hasActiveCaller ());
    QCOMPARE (model.activeCaller ()->callsign, QString {"W8AAA"});
    QCOMPARE (model.waitingCount (), 0);
    QCOMPARE (model.rowCount (), 1);
    QCOMPARE (model.callerAtRow (0)->callsign, QString {"W8AAA"});
    QVERIFY (model.data (model.index (0, 0),
                         StandardCallerQueueModel::ActiveRole).toBool ());
    QVERIFY (StandardCallerQueueModel::State::QsoActive == model.state ());
    QVERIFY (StandardCallerQueueModel::State::QsoActive
             == model.workflowState ());
    QCOMPARE (active_spy.count (), 0);
    QCOMPARE (count_spy.count (), 1);
    QCOMPARE (count_spy.takeFirst ().at (0).toInt (), 0);
  }

  void clearAllResetsRunButPreservesPauseControl ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    model.commitReplyBatch (true, true);
    model.skipActiveCaller (false);
    QVERIFY (model.isClosed ("W8AAA"));
    model.setPaused (true);

    model.clearAll ();
    QVERIFY (model.isEmpty ());
    QVERIFY (!model.isClosed ("W8AAA"));
    QVERIFY (model.isPaused ());
    QVERIFY (StandardCallerQueueModel::State::Paused == model.state ());
    QVERIFY (StandardCallerQueueModel::State::Idle == model.workflowState ());
  }

  void clearAllResetsPopulatedActiveAndWaitingRows ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    collect (model, caller ("W8AAA"));
    collect (model, caller ("K9BBB"));
    collect (model, caller ("N4CCC"));
    model.commitReplyBatch (true, true);
    model.setPaused (true);

    QSignalSpy active_spy {&model,
                           &StandardCallerQueueModel::activeCallerChanged};
    QSignalSpy count_spy {&model,
                          &StandardCallerQueueModel::waitingCountChanged};
    model.clearAll ();

    QVERIFY (!model.hasActiveCaller ());
    QCOMPARE (model.waitingCount (), 0);
    QCOMPARE (model.rowCount (), 0);
    QVERIFY (model.isEmpty ());
    QVERIFY (!model.isClosed ("W8AAA"));
    QVERIFY (model.isPaused ());
    QVERIFY (StandardCallerQueueModel::State::Paused == model.state ());
    QVERIFY (StandardCallerQueueModel::State::Idle == model.workflowState ());
    QCOMPARE (active_spy.count (), 1);
    QCOMPARE (count_spy.count (), 1);
    QCOMPARE (count_spy.takeFirst ().at (0).toInt (), 0);

    model.setPaused (false);
    QVERIFY (StandardCallerQueueModel::State::Idle == model.state ());
  }

  void ageIsClampedForFutureTimestamps ()
  {
    StandardCallerQueueModel model;
    startCollection (model);
    auto item = caller ("W8AAA");
    item.first_heard_utc = QDateTime {QDate {2999, 1, 1}, QTime {}, Qt::UTC};
    item.last_heard_utc = item.first_heard_utc;
    collect (model, item);
    model.commitReplyBatch (false, false);
    QCOMPARE (model.data (model.index (0, StandardCallerQueueModel::AgeColumn))
              .toString (), QString {"00:00"});
  }
};

QTEST_GUILESS_MAIN (TestStandardCallerQueue)

#include "test_standard_caller_queue.moc"

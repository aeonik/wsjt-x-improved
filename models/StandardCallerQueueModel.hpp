#ifndef STANDARD_CALLER_QUEUE_MODEL_HPP_
#define STANDARD_CALLER_QUEUE_MODEL_HPP_

#include <QAbstractTableModel>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

// All message fields have already been parsed by the normal FT8 message path.
// Keeping that policy at this boundary makes the queue independent of message
// text formatting and prevents it from acquiring a second FT8 parser.
struct StandardCallerReplyEligibility
{
  bool ordinary_ft8 {false};
  bool queue_enabled {false};
  bool active_local_cq_run {false};
  bool valid_standard_message {false};
  bool addressed_to_us {false};
  bool initial_cq_response {false};
};

bool isEligibleStandardCallerReply (StandardCallerReplyEligibility const&);

struct QueuedCaller
{
  enum class ResumeState
  {
    Fresh,
    Parked,
    WaitingToHear
  };

  QString callsign;
  QString grid;
  QString raw_message;

  int snr {0};
  int rx_df {0};
  int distance_km {0};
  float delta_time {0.f};

  bool caller_tx_even {false};
  bool automatic_selection {true};
  ResumeState resume_state {ResumeState::Fresh};
  int report_transmissions {0};

  QDateTime first_heard_utc;
  QDateTime last_heard_utc;
};

class StandardCallerQueueModel final
  : public QAbstractTableModel
{
  Q_OBJECT

public:
  static int constexpr DefaultCapacity {10};

  enum Column
  {
    CallsignColumn,
    GridColumn,
    SnrColumn,
    DfColumn,
    AgeColumn,
    StatusColumn,
    ColumnCount
  };

  enum Role
  {
    CallerRole = Qt::UserRole + 1,
    ActiveRole,
    CallsignRole,
    GridRole,
    SnrRole,
    DfRole,
    DeltaTimeRole,
    CallerTxEvenRole,
    FirstHeardRole,
    LastHeardRole,
    RawMessageRole,
    ResumeStateRole,
    AutomaticSelectionRole,
    ReportTransmissionsRole
  };

  enum class State
  {
    Idle,
    CollectingReplies,
    WaitingForSelection,
    QsoActive,
    AwaitingLoggingCompletion,
    Paused
  };
  Q_ENUM (State)

  enum class CandidateDisposition
  {
    Collected,
    UpdatedCandidate,
    Ineligible,
    InvalidCallsign,
    ActiveCaller,
    ClosedCaller,
    QueueFull
  };

  enum class ReplyOrdering
  {
    DecoderOrder,
    MaxDistance,
    MaxSnr,
    MinSnr
  };
  Q_ENUM (ReplyOrdering)

  enum class RemovalResult
  {
    NotFound,
    WaitingCallerRemoved,
    ActiveCallerRemoved
  };

  struct BatchResult
  {
    int added {0};
    int updated {0};
    int ignored {0};
    int overflow {0};
    QStringList overflow_callsigns;
    bool activated {false};
    bool waiting_for_selection {false};
  };

  explicit StandardCallerQueueModel (QObject * parent = nullptr);
  explicit StandardCallerQueueModel (int capacity, QObject * parent = nullptr);

  int rowCount (QModelIndex const& parent = QModelIndex {}) const override;
  int columnCount (QModelIndex const& parent = QModelIndex {}) const override;
  QVariant data (QModelIndex const&, int role = Qt::DisplayRole) const override;
  QVariant headerData (int section, Qt::Orientation,
                       int role = Qt::DisplayRole) const override;

  int capacity () const;
  int waitingCount () const;
  bool isEmpty () const;
  bool hasActiveCaller () const;
  QueuedCaller const * activeCaller () const;
  QueuedCaller const * callerAtRow (int row) const;
  QList<QueuedCaller> waitingCallers () const;

  State state () const;
  State workflowState () const;
  bool isPaused () const;
  bool isCollectingReplies () const;
  void setPaused (bool paused);

  // A run is finite. Starting another one forgets completed/skipped keys and
  // clears any stale callers before the next transmitted CQ is associated.
  void startNewRun ();
  bool beginReplyCollection ();
  CandidateDisposition collectCandidate (
      QueuedCaller const&, StandardCallerReplyEligibility const&);
  CandidateDisposition enqueueCaller (QueuedCaller const&);
  BatchResult commitReplyBatch (
      bool automatic_initial_selection_enabled,
      bool auto_seq_enabled,
      ReplyOrdering ordering = ReplyOrdering::DecoderOrder);
  void discardReplyBatch ();

  bool activateHead ();
  bool activateRow (int row);
  bool activateCallsign (QString const& callsign);

  bool markAwaitingLoggingCompletion ();
  bool completeActiveCaller (bool auto_advance);
  bool skipActiveCaller (bool auto_advance);
  bool parkActiveCaller (bool wait_for_fresh_decode);
  bool refreshCaller (QueuedCaller const&);
  void noteActiveReportTransmission ();

  bool moveToTop (int row);
  bool moveToTop (QString const& callsign);
  RemovalResult removeCallerAtRow (int row);
  RemovalResult removeCallsign (QString const& callsign);
  void clearWaiting ();
  void clearAll ();

  bool isClosed (QString const& callsign) const;
  static QString normalizedCallsign (QString const& callsign);

Q_SIGNALS:
  void activeCallerChanged ();
  void waitingCountChanged (int count);
  void stateChanged (StandardCallerQueueModel::State state);

private:
  struct PendingCandidate
  {
    QString key;
    QueuedCaller caller;
  };

  int displayRowOffset () const;
  int waitingIndexForKey (QString const& key) const;
  int rowForWaitingIndex (int waiting_index) const;
  bool finishActiveCaller (bool auto_advance);
  bool activateWaitingIndex (int waiting_index);
  void setWorkflowState (State state);
  void emitRowChanged (int row);
  QueuedCaller normalizedCaller (QueuedCaller const&) const;
  static void updateCaller (QueuedCaller& target,
                            QueuedCaller const& newest);
  static QString ageText (QueuedCaller const&, QDateTime const& now);
  static QString statusText (QueuedCaller const&, bool active);

  int m_capacity;
  QList<QueuedCaller> m_waiting;
  QueuedCaller m_active;
  bool m_has_active {false};

  QList<PendingCandidate> m_pending;
  QHash<QString, int> m_pending_indexes;
  QSet<QString> m_closed_keys;

  State m_workflow_state {State::Idle};
  bool m_paused {false};
  bool m_collecting_replies {false};
};

Q_DECLARE_METATYPE (QueuedCaller)
Q_DECLARE_METATYPE (StandardCallerQueueModel::State)

#endif

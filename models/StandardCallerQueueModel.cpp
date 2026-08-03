#include "StandardCallerQueueModel.hpp"

#include <algorithm>

#include <QBrush>
#include <QColor>
#include <QFont>
#include <QTimer>
#include <QVariant>

int constexpr StandardCallerQueueModel::DefaultCapacity;

bool isEligibleStandardCallerReply (StandardCallerReplyEligibility const& eligibility)
{
  return eligibility.ordinary_ft8
    && eligibility.queue_enabled
    && eligibility.active_local_cq_run
    && eligibility.valid_standard_message
    && eligibility.addressed_to_us
    && eligibility.initial_cq_response;
}

StandardCallerQueueModel::StandardCallerQueueModel (QObject * parent)
  : StandardCallerQueueModel {DefaultCapacity, parent}
{
}

StandardCallerQueueModel::StandardCallerQueueModel (int capacity,
                                                    QObject * parent)
  : QAbstractTableModel {parent}
  , m_capacity {qMax (0, capacity)}
{
  auto age_timer = new QTimer {this};
  connect (age_timer, &QTimer::timeout, this, [this] {
      if (rowCount ())
        {
          Q_EMIT dataChanged (index (0, AgeColumn),
                              index (rowCount () - 1, AgeColumn));
        }
    });
  age_timer->start (1000);
}

int StandardCallerQueueModel::rowCount (QModelIndex const& parent) const
{
  return parent.isValid () ? 0 : m_waiting.size () + displayRowOffset ();
}

int StandardCallerQueueModel::columnCount (QModelIndex const& parent) const
{
  return parent.isValid () ? 0 : ColumnCount;
}

QVariant StandardCallerQueueModel::data (QModelIndex const& model_index,
                                         int role) const
{
  if (!model_index.isValid ()
      || model_index.row () < 0
      || model_index.row () >= rowCount ()
      || model_index.column () < 0
      || model_index.column () >= ColumnCount)
    {
      return {};
    }

  auto const caller = callerAtRow (model_index.row ());
  if (!caller)
    {
      return {};
    }

  auto const active = m_has_active && 0 == model_index.row ();
  switch (role)
    {
    case CallerRole: return QVariant::fromValue (*caller);
    case ActiveRole: return active;
    case CallsignRole: return caller->callsign;
    case GridRole: return caller->grid;
    case SnrRole: return caller->snr;
    case DfRole: return caller->rx_df;
    case DeltaTimeRole: return caller->delta_time;
    case CallerTxEvenRole: return caller->caller_tx_even;
    case FirstHeardRole: return caller->first_heard_utc;
    case LastHeardRole: return caller->last_heard_utc;
    case RawMessageRole: return caller->raw_message;
    case ResumeStateRole:
      return static_cast<int> (caller->resume_state);
    case AutomaticSelectionRole: return caller->automatic_selection;
    case ReportTransmissionsRole: return caller->report_transmissions;

    case Qt::DisplayRole:
    case Qt::EditRole:
      switch (model_index.column ())
        {
        case CallsignColumn: return caller->callsign;
        case GridColumn: return caller->grid;
        case SnrColumn: return caller->snr;
        case DfColumn: return caller->rx_df;
        case AgeColumn:
          return ageText (*caller, QDateTime::currentDateTimeUtc ());
        case StatusColumn: return statusText (*caller, active);
        }
      break;

    case Qt::AccessibleTextRole:
      return QString {"%1 %2 %3 %4 %5"}
        .arg (caller->callsign)
        .arg (caller->grid)
        .arg (caller->snr)
        .arg (caller->rx_df)
        .arg (ageText (*caller, QDateTime::currentDateTimeUtc ()))
        + " " + statusText (*caller, active);

    case Qt::ToolTipRole:
      return caller->raw_message + "\n" + statusText (*caller, active);

    case Qt::TextAlignmentRole:
      if (SnrColumn == model_index.column ()
          || DfColumn == model_index.column ()
          || AgeColumn == model_index.column ())
        {
          return Qt::AlignRight + Qt::AlignVCenter;
        }
      return Qt::AlignLeft + Qt::AlignVCenter;

    case Qt::BackgroundRole:
      if (active)
        {
          return QBrush {QColor {255, 248, 176}};
        }
      break;

    case Qt::ForegroundRole:
      if (active)
        {
          return QBrush {Qt::black};
        }
      break;

    case Qt::FontRole:
      if (active)
        {
          QFont font;
          font.setBold (true);
          return font;
        }
      break;
    }

  return {};
}

QVariant StandardCallerQueueModel::headerData (int section,
                                               Qt::Orientation orientation,
                                               int role) const
{
  if (Qt::Horizontal == orientation && Qt::DisplayRole == role)
    {
      switch (section)
        {
        case CallsignColumn: return tr ("Callsign");
        case GridColumn: return tr ("Grid");
        case SnrColumn: return tr ("SNR");
        case DfColumn: return tr ("DF");
        case AgeColumn: return tr ("Age");
        case StatusColumn: return tr ("State");
        }
    }
  return QAbstractTableModel::headerData (section, orientation, role);
}

int StandardCallerQueueModel::capacity () const
{
  return m_capacity;
}

int StandardCallerQueueModel::waitingCount () const
{
  return m_waiting.size ();
}

bool StandardCallerQueueModel::isEmpty () const
{
  return !m_has_active && m_waiting.isEmpty ();
}

bool StandardCallerQueueModel::hasActiveCaller () const
{
  return m_has_active;
}

QueuedCaller const * StandardCallerQueueModel::activeCaller () const
{
  return m_has_active ? &m_active : nullptr;
}

QueuedCaller const * StandardCallerQueueModel::callerAtRow (int row) const
{
  if (row < 0)
    {
      return nullptr;
    }
  if (m_has_active)
    {
      if (!row)
        {
          return &m_active;
        }
      --row;
    }
  return row < m_waiting.size () ? &m_waiting.at (row) : nullptr;
}

QList<QueuedCaller> StandardCallerQueueModel::waitingCallers () const
{
  return m_waiting;
}

auto StandardCallerQueueModel::state () const -> State
{
  return m_paused ? State::Paused : m_workflow_state;
}

auto StandardCallerQueueModel::workflowState () const -> State
{
  return m_workflow_state;
}

bool StandardCallerQueueModel::isPaused () const
{
  return m_paused;
}

bool StandardCallerQueueModel::isCollectingReplies () const
{
  return m_collecting_replies;
}

void StandardCallerQueueModel::setPaused (bool paused)
{
  if (m_paused != paused)
    {
      m_paused = paused;
      Q_EMIT stateChanged (state ());
    }
}

void StandardCallerQueueModel::startNewRun ()
{
  clearAll ();
  setPaused (false);
}

bool StandardCallerQueueModel::beginReplyCollection ()
{
  if (m_collecting_replies)
    {
      return false;
    }

  m_pending.clear ();
  m_pending_indexes.clear ();
  m_collecting_replies = true;
  // Supplemental decode batches are orthogonal to the active QSO/logging
  // state. Only the first post-CQ batch owns the visible collection state.
  if (!m_has_active)
    {
      setWorkflowState (State::CollectingReplies);
    }
  return true;
}

auto StandardCallerQueueModel::collectCandidate (
    QueuedCaller const& candidate,
    StandardCallerReplyEligibility const& eligibility) -> CandidateDisposition
{
  if (!m_collecting_replies
      || !isEligibleStandardCallerReply (eligibility))
    {
      return CandidateDisposition::Ineligible;
    }

  auto caller = normalizedCaller (candidate);
  auto const key = caller.callsign;
  if (key.isEmpty ())
    {
      return CandidateDisposition::InvalidCallsign;
    }
  if (m_has_active && normalizedCallsign (m_active.callsign) == key)
    {
      return CandidateDisposition::ActiveCaller;
    }
  if (m_closed_keys.contains (key))
    {
      return CandidateDisposition::ClosedCaller;
    }

  auto const existing = m_pending_indexes.constFind (key);
  if (existing != m_pending_indexes.cend ())
    {
      updateCaller (m_pending[existing.value ()].caller, caller);
      return CandidateDisposition::UpdatedCandidate;
    }

  m_pending_indexes.insert (key, m_pending.size ());
  m_pending.append (PendingCandidate {key, caller});
  return CandidateDisposition::Collected;
}

auto StandardCallerQueueModel::enqueueCaller (QueuedCaller const& candidate)
  -> CandidateDisposition
{
  auto caller = normalizedCaller (candidate);
  auto const key = caller.callsign;
  if (key.isEmpty ())
    {
      return CandidateDisposition::InvalidCallsign;
    }
  if (m_has_active && normalizedCallsign (m_active.callsign) == key)
    {
      return CandidateDisposition::ActiveCaller;
    }
  if (m_closed_keys.contains (key))
    {
      return CandidateDisposition::ClosedCaller;
    }

  auto const waiting_index = waitingIndexForKey (key);
  if (waiting_index >= 0)
    {
      updateCaller (m_waiting[waiting_index], caller);
      emitRowChanged (rowForWaitingIndex (waiting_index));
      return CandidateDisposition::UpdatedCandidate;
    }
  if (m_waiting.size () >= m_capacity)
    {
      return CandidateDisposition::QueueFull;
    }

  auto const row = rowCount ();
  beginInsertRows (QModelIndex {}, row, row);
  m_waiting.append (caller);
  endInsertRows ();
  Q_EMIT waitingCountChanged (m_waiting.size ());
  if (!m_has_active)
    {
      setWorkflowState (State::WaitingForSelection);
    }
  return CandidateDisposition::Collected;
}

auto StandardCallerQueueModel::commitReplyBatch (
    bool automatic_initial_selection_enabled,
    bool auto_seq_enabled,
    ReplyOrdering ordering)
  -> BatchResult
{
  BatchResult result;
  if (!m_collecting_replies)
    {
      return result;
    }
  auto const prior_workflow_state = m_workflow_state;

  if (ReplyOrdering::DecoderOrder != ordering)
    {
      std::stable_sort (m_pending.begin (), m_pending.end (),
                        [ordering] (PendingCandidate const& lhs,
                                    PendingCandidate const& rhs) {
          switch (ordering)
            {
            case ReplyOrdering::MaxDistance:
              return lhs.caller.distance_km > rhs.caller.distance_km;
            case ReplyOrdering::MaxSnr:
              return lhs.caller.snr > rhs.caller.snr;
            case ReplyOrdering::MinSnr:
              return lhs.caller.snr < rhs.caller.snr;
            case ReplyOrdering::DecoderOrder:
              break;
            }
          return false;
        });
    }

  auto const old_waiting_count = m_waiting.size ();
  for (auto const& pending : m_pending)
    {
      if ((m_has_active
           && normalizedCallsign (m_active.callsign) == pending.key)
          || m_closed_keys.contains (pending.key))
        {
          ++result.ignored;
          continue;
        }

      auto const waiting_index = waitingIndexForKey (pending.key);
      if (waiting_index >= 0)
        {
          updateCaller (m_waiting[waiting_index], pending.caller);
          emitRowChanged (rowForWaitingIndex (waiting_index));
          ++result.updated;
        }
      else if (m_waiting.size () < m_capacity)
        {
          auto const row = rowCount ();
          beginInsertRows (QModelIndex {}, row, row);
          m_waiting.append (pending.caller);
          endInsertRows ();
          ++result.added;
        }
      else
        {
          ++result.overflow;
          result.overflow_callsigns.append (pending.caller.callsign);
        }
    }

  m_pending.clear ();
  m_pending_indexes.clear ();
  m_collecting_replies = false;

  if (old_waiting_count != m_waiting.size ())
    {
      Q_EMIT waitingCountChanged (m_waiting.size ());
    }

  if (!m_has_active && !m_waiting.isEmpty ()
      && automatic_initial_selection_enabled && auto_seq_enabled && !m_paused)
    {
      result.activated = activateHead ();
    }
  if (m_has_active)
    {
      if (State::AwaitingLoggingCompletion != prior_workflow_state)
        {
          setWorkflowState (State::QsoActive);
        }
    }
  else if (!result.activated && !m_waiting.isEmpty ())
    {
      setWorkflowState (State::WaitingForSelection);
      result.waiting_for_selection = true;
    }
  else if (!result.activated)
    {
      setWorkflowState (State::Idle);
    }

  return result;
}

void StandardCallerQueueModel::discardReplyBatch ()
{
  auto const prior_workflow_state = m_workflow_state;
  m_pending.clear ();
  m_pending_indexes.clear ();
  m_collecting_replies = false;
  if (m_has_active)
    {
      if (State::AwaitingLoggingCompletion != prior_workflow_state)
        {
          setWorkflowState (State::QsoActive);
        }
    }
  else if (!m_waiting.isEmpty ())
    {
      setWorkflowState (State::WaitingForSelection);
    }
  else
    {
      setWorkflowState (State::Idle);
    }
}

bool StandardCallerQueueModel::activateHead ()
{
  for (auto i = 0; i < m_waiting.size (); ++i)
    {
      if (m_waiting.at (i).automatic_selection)
        {
          return activateWaitingIndex (i);
        }
    }
  return false;
}

bool StandardCallerQueueModel::activateRow (int row)
{
  if (m_has_active)
    {
      return false;
    }
  return activateWaitingIndex (row);
}

bool StandardCallerQueueModel::activateCallsign (QString const& callsign)
{
  if (m_has_active)
    {
      return false;
    }
  return activateWaitingIndex (waitingIndexForKey (normalizedCallsign (callsign)));
}

bool StandardCallerQueueModel::markAwaitingLoggingCompletion ()
{
  if (!m_has_active || State::QsoActive != m_workflow_state)
    {
      return false;
    }
  setWorkflowState (State::AwaitingLoggingCompletion);
  return true;
}

bool StandardCallerQueueModel::completeActiveCaller (bool auto_advance)
{
  if (!m_has_active
      || State::AwaitingLoggingCompletion != m_workflow_state)
    {
      return false;
    }
  return finishActiveCaller (auto_advance);
}

bool StandardCallerQueueModel::skipActiveCaller (bool auto_advance)
{
  if (!m_has_active
      || (State::QsoActive != m_workflow_state
          && State::AwaitingLoggingCompletion != m_workflow_state))
    {
      return false;
    }
  return finishActiveCaller (auto_advance);
}

bool StandardCallerQueueModel::parkActiveCaller (bool wait_for_fresh_decode)
{
  if (!m_has_active
      || State::AwaitingLoggingCompletion == m_workflow_state)
    {
      return false;
    }

  beginResetModel ();
  m_active.resume_state = wait_for_fresh_decode
    ? QueuedCaller::ResumeState::WaitingToHear
    : QueuedCaller::ResumeState::Parked;
  m_active.automatic_selection = !wait_for_fresh_decode;
  m_waiting.append (m_active);
  m_active = {};
  m_has_active = false;
  endResetModel ();

  setWorkflowState (State::WaitingForSelection);
  Q_EMIT activeCallerChanged ();
  Q_EMIT waitingCountChanged (m_waiting.size ());
  return true;
}

bool StandardCallerQueueModel::refreshCaller (QueuedCaller const& candidate)
{
  auto const caller = normalizedCaller (candidate);
  auto const key = caller.callsign;
  if (key.isEmpty ())
    {
      return false;
    }

  if (m_has_active && normalizedCallsign (m_active.callsign) == key)
    {
      updateCaller (m_active, caller);
      emitRowChanged (0);
      return true;
    }

  auto const waiting_index = waitingIndexForKey (key);
  if (waiting_index < 0)
    {
      return false;
    }

  auto& waiting = m_waiting[waiting_index];
  updateCaller (waiting, caller);
  if (QueuedCaller::ResumeState::WaitingToHear == waiting.resume_state)
    {
      waiting.resume_state = QueuedCaller::ResumeState::Parked;
      waiting.automatic_selection = true;
    }
  emitRowChanged (rowForWaitingIndex (waiting_index));
  return true;
}

void StandardCallerQueueModel::noteActiveReportTransmission ()
{
  if (!m_has_active)
    {
      return;
    }
  ++m_active.report_transmissions;
  emitRowChanged (0);
}

bool StandardCallerQueueModel::moveToTop (int row)
{
  auto const waiting_index = row - displayRowOffset ();
  if (waiting_index < 0 || waiting_index >= m_waiting.size ())
    {
      return false;
    }
  if (!waiting_index)
    {
      return true;
    }

  auto const source_row = rowForWaitingIndex (waiting_index);
  auto const destination_row = rowForWaitingIndex (0);
  beginMoveRows (QModelIndex {}, source_row, source_row,
                 QModelIndex {}, destination_row);
  m_waiting.move (waiting_index, 0);
  endMoveRows ();
  return true;
}

bool StandardCallerQueueModel::moveToTop (QString const& callsign)
{
  auto const waiting_index = waitingIndexForKey (normalizedCallsign (callsign));
  return waiting_index >= 0 && moveToTop (rowForWaitingIndex (waiting_index));
}

auto StandardCallerQueueModel::removeCallerAtRow (int row) -> RemovalResult
{
  if (row < 0 || row >= rowCount ())
    {
      return RemovalResult::NotFound;
    }

  if (m_has_active && !row)
    {
      beginRemoveRows (QModelIndex {}, 0, 0);
      m_closed_keys.insert (normalizedCallsign (m_active.callsign));
      m_active = {};
      m_has_active = false;
      endRemoveRows ();
      m_pending.clear ();
      m_pending_indexes.clear ();
      m_collecting_replies = false;
      setWorkflowState (m_waiting.isEmpty ()
                        ? State::Idle : State::WaitingForSelection);
      setPaused (true);
      Q_EMIT activeCallerChanged ();
      return RemovalResult::ActiveCallerRemoved;
    }

  auto const waiting_index = row - displayRowOffset ();
  if (waiting_index < 0 || waiting_index >= m_waiting.size ())
    {
      return RemovalResult::NotFound;
    }
  beginRemoveRows (QModelIndex {}, row, row);
  m_waiting.removeAt (waiting_index);
  endRemoveRows ();
  Q_EMIT waitingCountChanged (m_waiting.size ());
  if (!m_has_active && m_waiting.isEmpty ()
      && !m_collecting_replies)
    {
      setWorkflowState (State::Idle);
    }
  return RemovalResult::WaitingCallerRemoved;
}

auto StandardCallerQueueModel::removeCallsign (QString const& callsign)
  -> RemovalResult
{
  auto const key = normalizedCallsign (callsign);
  if (m_has_active && normalizedCallsign (m_active.callsign) == key)
    {
      return removeCallerAtRow (0);
    }
  auto const waiting_index = waitingIndexForKey (key);
  return waiting_index < 0
    ? RemovalResult::NotFound
    : removeCallerAtRow (rowForWaitingIndex (waiting_index));
}

void StandardCallerQueueModel::clearWaiting ()
{
  m_pending.clear ();
  m_pending_indexes.clear ();
  m_collecting_replies = false;
  if (!m_waiting.isEmpty ())
    {
      auto const first = displayRowOffset ();
      beginRemoveRows (QModelIndex {}, first, first + m_waiting.size () - 1);
      m_waiting.clear ();
      endRemoveRows ();
      Q_EMIT waitingCountChanged (0);
    }
  if (!m_has_active)
    {
      setWorkflowState (State::Idle);
    }
}

void StandardCallerQueueModel::clearAll ()
{
  auto const had_active = m_has_active;
  auto const old_waiting_count = m_waiting.size ();
  if (had_active || old_waiting_count)
    {
      beginResetModel ();
      m_waiting.clear ();
      m_active = {};
      m_has_active = false;
      endResetModel ();
    }
  m_pending.clear ();
  m_pending_indexes.clear ();
  m_collecting_replies = false;
  m_closed_keys.clear ();
  setWorkflowState (State::Idle);
  if (had_active)
    {
      Q_EMIT activeCallerChanged ();
    }
  if (old_waiting_count)
    {
      Q_EMIT waitingCountChanged (0);
    }
}

bool StandardCallerQueueModel::isClosed (QString const& callsign) const
{
  return m_closed_keys.contains (normalizedCallsign (callsign));
}

QString StandardCallerQueueModel::normalizedCallsign (QString const& callsign)
{
  // The parser supplies the full callsign. Only canonical whitespace/case is
  // normalized here; portable and compound components are deliberately kept.
  return callsign.trimmed ().toUpper ();
}

int StandardCallerQueueModel::displayRowOffset () const
{
  return m_has_active ? 1 : 0;
}

int StandardCallerQueueModel::waitingIndexForKey (QString const& key) const
{
  for (auto i = 0; i < m_waiting.size (); ++i)
    {
      if (normalizedCallsign (m_waiting.at (i).callsign) == key)
        {
          return i;
        }
    }
  return -1;
}

int StandardCallerQueueModel::rowForWaitingIndex (int waiting_index) const
{
  return displayRowOffset () + waiting_index;
}

bool StandardCallerQueueModel::finishActiveCaller (bool auto_advance)
{
  auto const advance = auto_advance && !m_paused && !m_waiting.isEmpty ();
  beginRemoveRows (QModelIndex {}, 0, 0);
  m_closed_keys.insert (normalizedCallsign (m_active.callsign));
  m_active = {};
  m_has_active = false;
  if (advance)
    {
      m_active = m_waiting.takeFirst ();
      m_has_active = true;
    }
  endRemoveRows ();

  Q_EMIT activeCallerChanged ();
  if (advance)
    {
      Q_EMIT waitingCountChanged (m_waiting.size ());
      setWorkflowState (State::QsoActive);
      return true;
    }

  setWorkflowState (m_waiting.isEmpty ()
                    ? State::Idle : State::WaitingForSelection);
  return false;
}

bool StandardCallerQueueModel::activateWaitingIndex (int waiting_index)
{
  if (m_has_active
      || waiting_index < 0
      || waiting_index >= m_waiting.size ()
      || State::AwaitingLoggingCompletion == m_workflow_state)
    {
      return false;
    }

  auto const source_row = rowForWaitingIndex (waiting_index);
  if (source_row)
    {
      beginMoveRows (QModelIndex {}, source_row, source_row,
                     QModelIndex {}, 0);
    }
  m_active = m_waiting.takeAt (waiting_index);
  m_has_active = true;
  if (source_row)
    {
      endMoveRows ();
    }
  else
    {
      emitRowChanged (0);
    }

  Q_EMIT waitingCountChanged (m_waiting.size ());
  Q_EMIT activeCallerChanged ();
  setWorkflowState (State::QsoActive);
  return true;
}

void StandardCallerQueueModel::setWorkflowState (State new_state)
{
  if (State::Paused == new_state || m_workflow_state == new_state)
    {
      return;
    }
  auto const old_visible_state = state ();
  m_workflow_state = new_state;
  if (old_visible_state != state ())
    {
      Q_EMIT stateChanged (state ());
    }
}

void StandardCallerQueueModel::emitRowChanged (int row)
{
  if (row >= 0 && row < rowCount ())
    {
      Q_EMIT dataChanged (index (row, 0), index (row, ColumnCount - 1));
    }
}

QueuedCaller StandardCallerQueueModel::normalizedCaller (
    QueuedCaller const& original) const
{
  auto caller = original;
  caller.callsign = normalizedCallsign (caller.callsign);
  caller.grid = caller.grid.trimmed ().toUpper ();
  if (caller.first_heard_utc.isValid ())
    {
      caller.first_heard_utc = caller.first_heard_utc.toUTC ();
    }
  if (caller.last_heard_utc.isValid ())
    {
      caller.last_heard_utc = caller.last_heard_utc.toUTC ();
    }
  if (!caller.first_heard_utc.isValid ())
    {
      caller.first_heard_utc = caller.last_heard_utc.isValid ()
        ? caller.last_heard_utc : QDateTime::currentDateTimeUtc ();
    }
  if (!caller.last_heard_utc.isValid ())
    {
      caller.last_heard_utc = caller.first_heard_utc;
    }
  return caller;
}

void StandardCallerQueueModel::updateCaller (QueuedCaller& target,
                                             QueuedCaller const& newest)
{
  auto const first_heard = target.first_heard_utc;
  auto const resume_state = target.resume_state;
  auto const automatic_selection = target.automatic_selection;
  auto const report_transmissions = target.report_transmissions;
  target = newest;
  target.first_heard_utc = first_heard;
  target.resume_state = resume_state;
  target.automatic_selection = automatic_selection;
  target.report_transmissions = report_transmissions;
}

QString StandardCallerQueueModel::ageText (QueuedCaller const& caller,
                                           QDateTime const& now)
{
  auto seconds = caller.first_heard_utc.isValid ()
    ? caller.first_heard_utc.secsTo (now) : 0;
  seconds = qMax<qint64> (0, seconds);
  auto const hours = seconds / 3600;
  auto const minutes = (seconds % 3600) / 60;
  auto const remaining_seconds = seconds % 60;
  return hours
    ? QString {"%1:%2:%3"}.arg (hours, 2, 10, QLatin1Char {'0'})
      .arg (minutes, 2, 10, QLatin1Char {'0'})
      .arg (remaining_seconds, 2, 10, QLatin1Char {'0'})
    : QString {"%1:%2"}.arg (minutes, 2, 10, QLatin1Char {'0'})
      .arg (remaining_seconds, 2, 10, QLatin1Char {'0'});
}

QString StandardCallerQueueModel::statusText (QueuedCaller const& caller,
                                              bool active)
{
  QString status;
  if (active)
    {
      status = tr ("Active");
    }
  else
    {
      switch (caller.resume_state)
        {
        case QueuedCaller::ResumeState::Fresh:
          status = tr ("Waiting");
          break;
        case QueuedCaller::ResumeState::Parked:
          status = tr ("Parked");
          break;
        case QueuedCaller::ResumeState::WaitingToHear:
          status = tr ("Waiting to hear");
          break;
        }
    }
  if (caller.report_transmissions)
    {
      status += tr (" (report x%1)").arg (caller.report_transmissions);
    }
  return status;
}

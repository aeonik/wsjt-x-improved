// -*- Mode: C++ -*-
#ifndef LOG_QSO_AUTOMATION_HPP
#define LOG_QSO_AUTOMATION_HPP

namespace LogQsoAutomation
{
  // Fox operation remains inherently automatic.  Every other activity
  // follows the operator's explicit automatic-logging preference.
  constexpr bool accept_without_prompt (bool auto_log_enabled,
                                         bool fox_operation)
  {
    return auto_log_enabled || fox_operation;
  }
}

#endif // LOG_QSO_AUTOMATION_HPP

#pragma once

#include "cloudprovider.h"
#include <functional>

namespace Cloud {
enum class Choice { Ask, Merge, UseComputer, UseDrive };

struct Request {
    QString databasePath;
    Account account;
    bool connect = false;  // True only when the person explicitly connects.
    bool createFolder = false;
    Choice choice = Choice::Ask;
    QString confirmation;  // The drive state the person agreed to replace or use.
    std::function<bool()> canceled;
    std::function<void(const QString &)> activity;
    std::function<void(int, int)> progress;
    // Finish the active listen before replacing local music. Return false on cancellation.
    std::function<bool()> beforeReplace;
};

struct Result {
    enum Status { Success, Failure, MissingFolder, ChooseDatabase, Reconnect, Canceled };
    Status status = Failure;
    Account account;
    QString detail;
    QString confirmation;
    qint64 pending = -1;
    bool changed = false;
    bool replaced = false;
    bool linked = false;
};
Result synchronize(const Request &request);
// Read the local database only. A negative count means the count is unavailable.
qint64 pendingChanges(const QString &databasePath, const Account &account);
}

namespace Cloud {
// Use a drive supplied by the caller when exercising the complete transfer protocol offline.
Result synchronizeWith(const Request &request, Provider &drive);
}

// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include <QString>
namespace TlsRuntime {
bool initialize();
QString diagnostic();
bool validCatalogSample(const QByteArray &body);
int probe();
}

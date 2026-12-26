// SPDX-License-Identifier: LGPL-3.0-or-later

import ardora.physicallayer.wireless.ais.AisReceiver;

module ObservedAisReceiver extends AisReceiver
{
    parameters:
        @class(::inet::aistest::ObservedAisReceiver);
}

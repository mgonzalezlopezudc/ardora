package bookaccess;

import ardora.linklayer.acoustic.AcousticSlottedAlohaInterface;

module AlternatingInterface extends AcousticSlottedAlohaInterface
{
    parameters:
        mac.typename = default("bookaccess.AlternatingMac");
}

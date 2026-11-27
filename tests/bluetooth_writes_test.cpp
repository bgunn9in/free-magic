#include "../driver/BluetoothWrites.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>

int main()
{
    free_magic::driver::BluetoothWrites writes;
    assert(!writes.busy());
    const auto unsent = writes.begin();
    assert(writes.busy());
    writes.reject(unsent);
    assert(!writes.busy());

    const auto cancelled = writes.begin();
    // Cancellation after dispatch does not establish whether the device will reply.
    assert(writes.busy());
    writes.reply();
    const auto later = writes.begin();
    writes.reject(cancelled);
    assert(writes.busy());
    writes.reject(later);
    assert(!writes.busy());

    const auto disconnected = writes.begin();
    writes.reconnect();
    const auto reconnected = writes.begin();
    writes.reject(disconnected);
    assert(writes.busy());
    writes.reject(reconnected);
    assert(!writes.busy());

    writes.begin();
    const auto overlappingRejection = writes.begin();
    writes.reject(overlappingRejection);
    assert(writes.busy());
    writes.reply();
    assert(!writes.busy());

    writes.begin();
    writes.begin();
    writes.begin();
    writes.reply();
    writes.reply();
    writes.reply();
    assert(writes.busy());
    writes.reconnect();
    assert(!writes.busy());
}

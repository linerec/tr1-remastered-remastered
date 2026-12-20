#pragma once

namespace trmod {
// A depth-limited portal can enlarge a room's bounds without traversing
// its exits. A later, shorter path may see precisely that same rectangle.
// Consume the deferred traversal once, before entering any of its children.
struct PortalExpansion {
    bool pending = false;
    bool visit(bool active, bool grew, bool capped) {
        const bool need = !active || grew || pending;
        pending = capped && need;
        return !capped && need;
    }
};
}

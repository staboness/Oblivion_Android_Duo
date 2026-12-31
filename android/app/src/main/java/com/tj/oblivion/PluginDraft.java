package com.tj.oblivion;

import java.util.ArrayList;
import java.util.List;

/** A launcher edit is local until Apply. The base file is pinned at position zero. */
final class PluginDraft {
    private final PluginSelection source;
    final List<String> order;

    PluginDraft(PluginSelection selection) {
        source = selection;
        order = new ArrayList<>(selection.initialOrder);
    }

    boolean changed() { return !order.equals(source.initialOrder); }

    void enable(String name, boolean enabled) {
        PluginSelection.Entry entry = source.entries.get(name);
        if (entry == null || name.equalsIgnoreCase(PluginSelection.BASE)) return;
        name = entry.name;
        if (!enabled) { order.remove(name); return; }
        if (entry.error != null || order.contains(name)) return;
        int i = 0;
        for (String other : order) {
            if (source.group(other) > source.group(name) || requires(other, name)) break;
            i++;
        }
        order.add(i, name);
    }

    private boolean requires(String dependent, String master) {
        for (String name : source.entries.get(dependent).masters)
            if (name.equalsIgnoreCase(master)) return true;
        return false;
    }

    boolean move(String name, int to) {
        int from = order.indexOf(name);
        if (from <= 0 || to <= 0 || to >= order.size()) return false;
        int step = Integer.compare(to, from);
        for (int i = from; i != to;) {
            i += step;
            String crossed = order.get(i);
            if (source.group(crossed) != source.group(name)
                    || (step < 0 ? requires(name, crossed) : requires(crossed, name))) return false;
        }
        order.add(to, order.remove(from));
        return true;
    }
}

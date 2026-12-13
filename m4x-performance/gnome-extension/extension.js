import Gio from 'gi://Gio';
import GLib from 'gi://GLib';

import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import * as PopupMenu from 'resource:///org/gnome/shell/ui/popupMenu.js';

const TUNED_BUS = 'com.redhat.tuned';
const TUNED_PATH = '/Tuned';
const TUNED_IFACE = 'com.redhat.tuned.control';

const UPOWER_BUS = 'org.freedesktop.UPower';
const UPOWER_PATH = '/org/freedesktop/UPower';
const UPOWER_IFACE = 'org.freedesktop.UPower';
const UPOWER_DEV_PATH = '/org/freedesktop/UPower/devices/DisplayDevice';
const UPOWER_DEV_IFACE = 'org.freedesktop.UPower.Device';

const PPD_TO_TUNED = {
    'performance': 'throughput-performance',
    'balanced': 'balanced',
    'power-saver': 'powersave',
};

const TIER_CLASSES = ['m4x-tier-green', 'm4x-tier-yellow', 'm4x-tier-red'];
const IND_CLASSES = ['m4x-indicator-green', 'm4x-indicator-yellow', 'm4x-indicator-red'];

const TIER_META = {
    green: {
        subtitle: 'M4X',
        headerSubtitle: pct => pct !== null ? `M4X · Full Speed (${pct}%)` : 'M4X · Full Speed (AC)',
        cssClass: 'm4x-tier-green',
        indClass: 'm4x-indicator-green',
    },
    yellow: {
        subtitle: 'M4X · Low',
        headerSubtitle: pct => `M4X · Yellow Tier (${pct}%)`,
        cssClass: 'm4x-tier-yellow',
        indClass: 'm4x-indicator-yellow',
    },
    red: {
        subtitle: 'M4X · Save',
        headerSubtitle: pct => `M4X · Red Tier (${pct}%)`,
        cssClass: 'm4x-tier-red',
        indClass: 'm4x-indicator-red',
    },
};

export default class M4XPowerModeExtension extends Extension {
    enable() {
        this._isM4X = false;
        this._onBattery = false;
        this._batteryPct = 100;
        this._m4xItem = null;
        this._indicator = null;
        this._toggle = null;
        this._origSyncProfiles = null;
        this._origSync = null;
        this._clickedSignalId = 0;
        this._dbusSignalId = 0;
        this._upowerDaemonSignalId = 0;
        this._upowerDevSignalId = 0;
        this._retryTimeoutId = 0;
        this._itemSignals = [];

        this._watchTuneD();
        this._watchUPower();
        this._attachToggle();
    }

    disable() {
        if (this._retryTimeoutId) {
            GLib.Source.remove(this._retryTimeoutId);
            this._retryTimeoutId = 0;
        }

        if (this._dbusSignalId) {
            Gio.DBus.system.signal_unsubscribe(this._dbusSignalId);
            this._dbusSignalId = 0;
        }
        if (this._upowerDaemonSignalId) {
            Gio.DBus.system.signal_unsubscribe(this._upowerDaemonSignalId);
            this._upowerDaemonSignalId = 0;
        }
        if (this._upowerDevSignalId) {
            Gio.DBus.system.signal_unsubscribe(this._upowerDevSignalId);
            this._upowerDevSignalId = 0;
        }

        this._detachItemSignals();
        this._clearTierClasses();

        if (this._toggle) {
            if (this._clickedSignalId) {
                this._toggle.disconnect(this._clickedSignalId);
                this._clickedSignalId = 0;
            }
            if (this._m4xItem) {
                this._m4xItem.destroy();
                this._m4xItem = null;
            }
            if (this._origSyncProfiles) {
                this._toggle._syncProfiles = this._origSyncProfiles;
                this._origSyncProfiles = null;
            }
            if (this._origSync) {
                this._toggle._sync = this._origSync;
                this._origSync = null;
            }
            this._toggle.menu?.setHeader('power-profile-balanced-symbolic', 'Power Mode', '');
            if (this._toggle._proxy?.g_name_owner)
                this._toggle._syncProfiles();
            this._toggle._sync();
            this._toggle = null;
        }
        this._indicator = null;
    }

    _currentTier() {
        if (!this._onBattery)
            return 'green';
        if (this._batteryPct <= 10)
            return 'red';
        if (this._batteryPct <= 15)
            return 'yellow';
        return 'green';
    }

    _clearTierClasses() {
        for (const cls of TIER_CLASSES) {
            this._toggle?.remove_style_class_name(cls);
            this._toggle?.menu?.actor?.remove_style_class_name(cls);
        }
        for (const cls of IND_CLASSES)
            this._indicator?._indicator?.remove_style_class_name(cls);
    }

    _applyTierClasses(tier) {
        this._clearTierClasses();
        const meta = TIER_META[tier];
        if (!meta)
            return;
        this._toggle?.add_style_class_name(meta.cssClass);
        this._toggle?.menu?.actor?.add_style_class_name(meta.cssClass);
        this._indicator?._indicator?.add_style_class_name(meta.indClass);
    }

    _watchUPower() {
        this._upowerDaemonSignalId = Gio.DBus.system.signal_subscribe(
            UPOWER_BUS,
            'org.freedesktop.DBus.Properties',
            'PropertiesChanged',
            UPOWER_PATH,
            UPOWER_IFACE,
            Gio.DBusSignalFlags.NONE,
            (_conn, _sender, _path, _iface, _signal, params) => {
                const [, changed] = params.deepUnpack();
                if ('OnBattery' in changed) {
                    this._onBattery = Boolean(changed.OnBattery.unpack());
                    this._toggle?._sync();
                }
            }
        );

        this._upowerDevSignalId = Gio.DBus.system.signal_subscribe(
            UPOWER_BUS,
            'org.freedesktop.DBus.Properties',
            'PropertiesChanged',
            UPOWER_DEV_PATH,
            UPOWER_DEV_IFACE,
            Gio.DBusSignalFlags.NONE,
            (_conn, _sender, _path, _iface, _signal, params) => {
                const [, changed] = params.deepUnpack();
                if ('Percentage' in changed) {
                    this._batteryPct = Math.round(Number(changed.Percentage.unpack()));
                    this._toggle?._sync();
                }
            }
        );

        this._queryUPowerProp(UPOWER_PATH, UPOWER_IFACE, 'OnBattery', val => {
            this._onBattery = Boolean(val);
            this._toggle?._sync();
        });
        this._queryUPowerProp(UPOWER_DEV_PATH, UPOWER_DEV_IFACE, 'Percentage', val => {
            this._batteryPct = Math.round(Number(val));
            this._toggle?._sync();
        });
    }

    _queryUPowerProp(path, iface, prop, onValue) {
        Gio.DBus.system.call(
            UPOWER_BUS,
            path,
            'org.freedesktop.DBus.Properties',
            'Get',
            new GLib.Variant('(ss)', [iface, prop]),
            GLib.VariantType.new('(v)'),
            Gio.DBusCallFlags.NONE,
            -1,
            null,
            (conn, res) => {
                try {
                    const out = conn.call_finish(res);
                    const [variant] = out.deepUnpack();
                    onValue(variant.unpack());
                } catch (_e) {
                    // Leave safe default if UPower is momentarily unavailable
                }
            }
        );
    }

    _watchTuneD() {
        this._dbusSignalId = Gio.DBus.system.signal_subscribe(
            TUNED_BUS,
            TUNED_IFACE,
            'profile_changed',
            TUNED_PATH,
            null,
            Gio.DBusSignalFlags.NONE,
            (_conn, _sender, _path, _iface, _signal, params) => {
                const [profileName, ok] = params.deepUnpack();
                if (ok) {
                    this._isM4X = profileName === 'M4X';
                    this._toggle?._sync();
                }
            }
        );

        this._refreshActiveProfile();
    }

    _refreshActiveProfile() {
        Gio.DBus.system.call(
            TUNED_BUS,
            TUNED_PATH,
            TUNED_IFACE,
            'active_profile',
            null,
            GLib.VariantType.new('(s)'),
            Gio.DBusCallFlags.NONE,
            -1,
            null,
            (conn, res) => {
                try {
                    const out = conn.call_finish(res);
                    const [profile] = out.deepUnpack();
                    this._isM4X = profile === 'M4X';
                    this._toggle?._sync();
                } catch (e) {
                    logError(e, 'M4X Power Mode: failed to query active_profile');
                }
            }
        );
    }

    _switchTuneD(profileName) {
        Gio.DBus.system.call(
            TUNED_BUS,
            TUNED_PATH,
            TUNED_IFACE,
            'switch_profile',
            new GLib.Variant('(s)', [profileName]),
            GLib.VariantType.new('(bs)'),
            Gio.DBusCallFlags.NONE,
            -1,
            null,
            (conn, res) => {
                try {
                    const out = conn.call_finish(res);
                    const [ok, msg] = out.deepUnpack();
                    if (ok) {
                        this._isM4X = profileName === 'M4X';
                        this._toggle?._sync();
                    } else {
                        log(`M4X Power Mode switch failed: ${msg}`);
                    }
                } catch (e) {
                    logError(e, `M4X Power Mode: failed to switch_profile(${profileName})`);
                }
            }
        );
    }

    _detachItemSignals() {
        for (const [obj, id] of this._itemSignals) {
            try {
                obj.disconnect(id);
            } catch (_e) {
                // Item may already be destroyed by _profileSection.removeAll()
            }
        }
        this._itemSignals = [];
    }

    _attachToggle() {
        const indicator = Main.panel.statusArea.quickSettings?._powerProfiles;
        const toggle = indicator?._powerProfilesToggle;
        if (!toggle) {
            if (!this._retryTimeoutId) {
                this._retryTimeoutId = GLib.timeout_add(GLib.PRIORITY_DEFAULT, 250, () => {
                    this._retryTimeoutId = 0;
                    this._attachToggle();
                    return GLib.SOURCE_REMOVE;
                });
            }
            return;
        }

        this._indicator = indicator;
        this._toggle = toggle;
        this._origSyncProfiles = toggle._syncProfiles;
        this._origSync = toggle._sync;

        const self = this;

        toggle._syncProfiles = function () {
            self._detachItemSignals();
            self._origSyncProfiles.call(this);

            for (const [profile, item] of this._profileItems) {
                const id = item.connect('activate', () => {
                    if (self._isM4X) {
                        const target = PPD_TO_TUNED[profile];
                        if (target)
                            self._switchTuneD(target);
                    }
                });
                self._itemSignals.push([item, id]);
            }

            if (self._m4xItem) {
                self._m4xItem.destroy();
                self._m4xItem = null;
            }
            const m4xItem = new PopupMenu.PopupImageMenuItem(
                'M4X',
                'power-profile-performance-symbolic'
            );
            m4xItem.add_style_class_name('m4x-menu-item');
            m4xItem.connect('destroy', () => {
                if (self._m4xItem === m4xItem)
                    self._m4xItem = null;
            });
            m4xItem.connect('activate', () => {
                self._switchTuneD('M4X');
            });
            self._m4xItem = m4xItem;
            this._profileSection.addMenuItem(m4xItem, 0);
            this.menuEnabled = this._profileItems.size + 1 > 2;
        };

        toggle._sync = function () {
            if (self._isM4X) {
                this.visible = this._proxy?.g_name_owner !== null;
                if (!this.visible)
                    return;

                for (const [, item] of this._profileItems)
                    item.setOrnament(PopupMenu.Ornament.NONE);
                self._m4xItem?.setOrnament(PopupMenu.Ornament.CHECK);

                const tier = self._currentTier();
                const meta = TIER_META[tier];
                self._applyTierClasses(tier);

                this.set({
                    subtitle: meta.subtitle,
                    iconName: 'power-profile-performance-symbolic',
                });
                this.checked = true;
                this.menu?.setHeader(
                    'power-profile-performance-symbolic',
                    'Power Mode',
                    meta.headerSubtitle(self._onBattery ? self._batteryPct : null)
                );
            } else {
                self._clearTierClasses();
                self._origSync.call(this);
                if (this.visible) {
                    self._m4xItem?.setOrnament(PopupMenu.Ornament.NONE);
                    this.menu?.setHeader('power-profile-balanced-symbolic', 'Power Mode', '');
                }
            }
        };

        this._clickedSignalId = toggle.connect('clicked', () => {
            if (this._isM4X)
                this._switchTuneD('balanced');
        });

        if (toggle._proxy?.g_name_owner)
            toggle._syncProfiles();
        toggle._sync();
    }
}

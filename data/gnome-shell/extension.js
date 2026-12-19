// SPDX-License-Identifier: MIT
/*
 * OLED Refresh Quick Settings tile.
 *
 * The launcher writes keep_in_settings to ~/.config/oled-refresh.conf.
 * This extension watches that file and shows or hides the tile.
 */

import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import GObject from 'gi://GObject';

import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import * as QuickSettings from 'resource:///org/gnome/shell/ui/quickSettings.js';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';

const CONFIG_NAME = 'oled-refresh.conf';

function runApp(argument) {
	Main.panel.closeQuickSettings();
	GLib.spawn_command_line_async(`oled-refresh ${argument}`);
}

const OledToggle = GObject.registerClass(
class OledToggle extends QuickSettings.QuickMenuToggle {
	_init() {
		super._init({
			title: 'OLED',
			subtitle: 'OLED Refresh',
			iconName: 'oled-refresh-symbolic',
			toggleMode: false,
			menuEnabled: true,
		});

		this.menuButtonAccessibleName = 'Open OLED Refresh';
		this.connect('clicked', () => runApp('--start'));

		const clickedId = GObject.signal_lookup('clicked', this._menuButton);
		GObject.signal_handlers_disconnect_matched(
			this._menuButton,
			GObject.SignalMatchType.ID,
			clickedId,
			0,
			null,
			null,
			null);
		this._menuButton.connect('clicked', () => runApp('--open'));
	}
});

const OledIndicator = GObject.registerClass(
class OledIndicator extends QuickSettings.SystemIndicator {
	_init() {
		super._init();
		this.quickSettingsItems.push(new OledToggle());
	}

	destroy() {
		this.quickSettingsItems.forEach(item => item.destroy());
		super.destroy();
	}
});

export default class OledRefreshExtension extends Extension {
	enable() {
		this._indicator = null;
		this._monitor = Gio.File.new_for_path(GLib.get_user_config_dir())
			.monitor_directory(Gio.FileMonitorFlags.NONE, null);
		this._monitor.connect('changed', (_monitor, file) => {
			if (file.get_basename() === CONFIG_NAME)
				this._sync();
		});
		this._sync();
	}

	disable() {
		this._monitor?.cancel();
		this._monitor = null;
		this._hideItem();
	}

	_settingsEnabled() {
		const path = GLib.build_filenamev([GLib.get_user_config_dir(), CONFIG_NAME]);
		try {
			const [ok, bytes] = GLib.file_get_contents(path);
			if (!ok)
				return false;
			return new TextDecoder().decode(bytes)
				.split('\n')
				.some(line => line.trim() === 'keep_in_settings=true');
		} catch (e) {
			return false;
		}
	}

	_sync() {
		if (this._settingsEnabled())
			this._showItem();
		else
			this._hideItem();
	}

	_showItem() {
		if (this._indicator)
			return;

		const qs = Main.panel.statusArea.quickSettings;
		this._indicator = new OledIndicator();
		qs.addExternalIndicator(this._indicator);

		const item = this._indicator.quickSettingsItems[0];
		const airplane = qs.menu._grid.get_children()
			.find(child => child.title === 'Airplane Mode');
		if (airplane)
			qs.menu._grid.set_child_above_sibling(item, airplane);
	}

	_hideItem() {
		this._indicator?.destroy();
		this._indicator = null;
	}
}

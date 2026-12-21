package lpsh.nativeclient.settings;

import lpsh.nativeclient.input.InputAction;
import lpsh.nativeclient.input.BindingValidator;
import lpsh.nativeclient.input.ControllerRumble;
import lpsh.nativeclient.legacy.NativeSaveMigrator;
import lpsh.nativeclient.mods.TexturePackManager;
import lpsh.nativeclient.online.DirectOnlineClient;
import lpsh.nativeclient.platform.NativeConfig;
import lpsh.nativeclient.platform.DiagnosticLog;

import javax.swing.BorderFactory;
import javax.swing.JButton;
import javax.swing.JCheckBox;
import javax.swing.JComboBox;
import javax.swing.JDialog;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JList;
import javax.swing.JOptionPane;
import javax.swing.JPanel;
import javax.swing.JScrollPane;
import javax.swing.JSpinner;
import javax.swing.JTabbedPane;
import javax.swing.JTable;
import javax.swing.JTextField;
import javax.swing.ListSelectionModel;
import javax.swing.SpinnerNumberModel;
import javax.swing.SwingUtilities;
import javax.swing.SwingWorker;
import javax.swing.Timer;
import javax.swing.table.AbstractTableModel;
import javax.swing.DefaultCellEditor;
import java.awt.BorderLayout;
import java.awt.Desktop;
import java.awt.Dimension;
import java.awt.GridBagConstraints;
import java.awt.GridBagLayout;
import java.awt.Insets;
import java.awt.KeyboardFocusManager;
import java.awt.KeyEventDispatcher;
import java.awt.event.KeyEvent;
import java.awt.event.WindowAdapter;
import java.awt.event.WindowEvent;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.Duration;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.Arrays;

public final class SettingsMain {
    private SettingsMain() {
    }

    public static void main(String[] args) {
        if (Arrays.asList(args).contains("--run-game")) {
            lpsh.nativeclient.Main.main(Arrays.stream(args)
                    .filter(argument -> !"--run-game".equals(argument)).toArray(String[]::new));
            return;
        }
        SwingUtilities.invokeLater(() -> {
            try {
                new Window().show();
            } catch (IOException exception) {
                JOptionPane.showMessageDialog(null, exception.getMessage(),
                        "Lost Planet SH Settings", JOptionPane.ERROR_MESSAGE);
            }
        });
    }

    private static final class Window {
        private final JFrame frame = new JFrame("Lost Planet SH — Launcher and Settings");
        private final JTabbedPane profileTabs = new JTabbedPane();
        private final JComboBox<String> orientation =
                new JComboBox<>(new String[]{"landscape-left", "landscape-right", "portrait"});
        private final JComboBox<String> windowMode =
                new JComboBox<>(new String[]{"windowed", "borderless", "fullscreen"});
        private final JComboBox<String> resolution =
                new JComboBox<>(new String[]{"854x480", "1280x720", "1600x900", "1920x1080",
                        "2560x1440", "3840x2160"});
        private final JComboBox<String> textureFilter =
                new JComboBox<>(new String[]{"nearest", "bilinear"});
        private final JComboBox<String> hudFilter =
                new JComboBox<>(new String[]{"nearest", "linear"});
        private final JComboBox<Integer> msaa =
                new JComboBox<>(new Integer[]{0, 2, 4, 8});
        private final JSpinner sharpenStrength =
                new JSpinner(new SpinnerNumberModel(25, 0, 100, 1));
        private final JSpinner renderScale =
                new JSpinner(new SpinnerNumberModel(1, 1, 4, 1));
        private final JLabel framebufferEstimate =
                new JLabel("3D framebuffer: calculating...");
        private final JSpinner fov = new JSpinner(new SpinnerNumberModel(56, 40, 120, 1));
        private final JSpinner monitor = new JSpinner(new SpinnerNumberModel(0, 0, 15, 1));
        private final JCheckBox vsync = new JCheckBox("Vertical synchronization");
        private final JComboBox<String> inputDevice =
                new JComboBox<>(new String[]{"Controller", "Keyboard"});
        private final JComboBox<String> controlScheme =
                new JComboBox<>(new String[]{"Type A", "Type B"});
        private final JLabel inputOrientation = new JLabel("landscape-left (Default)");
        private final JTextField selectedController = new JTextField("auto", 18);
        private final JSpinner deadZone = new JSpinner(new SpinnerNumberModel(0.2, 0.0, 0.9, 0.05));
        private final JSpinner vibration = new JSpinner(new SpinnerNumberModel(1.0, 0.0, 1.0, 0.1));
        private final BindingModel bindings = new BindingModel();
        private final JTable bindingTable = new JTable(bindings);
        private final JButton testVibration = new JButton("Test Vibration");
        private final TexturePackModel texturePacks;
        private final JTextField preferredGpu = new JTextField("auto", 24);
        private final JCheckBox safeMode = new JCheckBox("Safe mode (disable texture packs)");
        private final JCheckBox diagnostics = new JCheckBox("Write diagnostic logs");
        private final JCheckBox debugMenu = new JCheckBox("Start in recovered Debug Menu");
        private final JTextField serverBaseUrl = new JTextField(28);
        private final JTextField onlineAddress = new JTextField("127.0.0.1", 18);
        private final JSpinner onlinePort =
                new JSpinner(new SpinnerNumberModel(27020, 1, 65535, 1));
        private final JCheckBox friendlyFire = new JCheckBox("Friendly fire");
        private final MissionTestingModel missionTesting = new MissionTestingModel();
        private final JTable missionTable = new JTable(missionTesting);
        private final JCheckBox invincibility = new JCheckBox("Invincibility");
        private final JCheckBox unlimitedTeng = new JCheckBox("Unlimited T-ENG");
        private final JCheckBox unlimitedAmmo = new JCheckBox("Unlimited ammo");
        private final Map<String, NativeConfig> profileConfigs = new LinkedHashMap<>();
        private String currentProfile = "Player1";
        private NativeConfig config;
        private boolean loadingInput;
        private boolean switchingProfile;
        private boolean localPairStarting;

        private Window() throws IOException {
            profileConfigs.put("Player1", NativeConfig.loadProfile("Player1"));
            profileConfigs.put("Player2", NativeConfig.loadProfile("Player2"));
            this.config = profileConfigs.get(currentProfile);
            texturePacks = new TexturePackModel(config);
            build();
            load(config);
        }

        private void show() {
            frame.setVisible(true);
        }

        private void build() {
            frame.setDefaultCloseOperation(JFrame.DISPOSE_ON_CLOSE);
            resolution.setEditable(true);
            resolution.addActionListener(event -> updateFramebufferEstimate());
            orientation.addActionListener(event -> {
                updateFramebufferEstimate();
                updateInputContext(!loadingInput);
            });
            renderScale.addChangeListener(event -> updateFramebufferEstimate());
            frame.setMinimumSize(new Dimension(760, 680));
            profileTabs.addTab("Player 1", new JLabel("  Configure and launch Player 1  "));
            profileTabs.addTab("Player 2", new JLabel("  Configure and launch Player 2  "));
            profileTabs.setPreferredSize(new Dimension(720, 58));
            profileTabs.addChangeListener(event -> switchProfile(profileTabs.getSelectedIndex()));
            frame.add(profileTabs, BorderLayout.NORTH);
            JTabbedPane tabs = new JTabbedPane();
            tabs.addTab("Display", displayPanel());
            tabs.addTab("Input", inputPanel());
            tabs.addTab("Texture Packs", texturePanel());
            tabs.addTab("Online", onlinePanel());
            tabs.addTab("Testing", testingPanel());
            tabs.addTab("Advanced", advancedPanel());
            frame.add(tabs, BorderLayout.CENTER);

            JButton save = new JButton("Save Current Profile");
            save.addActionListener(event -> save(true));
            JButton launch = new JButton("Launch Offline");
            launch.addActionListener(event -> launchGame("offline", "versus"));
            JButton localVersus = new JButton("Launch Local Versus");
            localVersus.addActionListener(event -> launchLocalPair("versus", localVersus));
            JButton localCoop = new JButton("Launch Local Co-op");
            localCoop.addActionListener(event -> launchLocalPair("coop", localCoop));
            JButton close = new JButton("Close");
            close.addActionListener(event -> frame.dispose());
            JPanel buttons = new JPanel();
            buttons.add(save);
            buttons.add(launch);
            buttons.add(localVersus);
            buttons.add(localCoop);
            buttons.add(close);
            frame.add(buttons, BorderLayout.SOUTH);
            frame.pack();
            frame.setLocationRelativeTo(null);
        }

        private JPanel displayPanel() {
            JPanel panel = form();
            addRow(panel, 0, "Orientation", orientation);
            addRow(panel, 1, "Startup window mode", windowMode);
            addRow(panel, 2, "Resolution", resolution);
            addRow(panel, 3, "Internal render scale", renderScale);
            addRow(panel, 4, "3D texture filter", textureFilter);
            addRow(panel, 5, "HUD filter", hudFilter);
            addRow(panel, 6, "MSAA", msaa);
            addRow(panel, 7, "Sharpen strength", sharpenStrength);
            addRow(panel, 8, "Field of View (Default: 56)", fov);
            addRow(panel, 9, "Monitor index", monitor);
            addRow(panel, 10, "", vsync);
            addRow(panel, 11, "", framebufferEstimate);
            return panel;
        }

        private void switchProfile(int selectedIndex) {
            if (switchingProfile) return;
            String next = selectedIndex == 1 ? "Player2" : "Player1";
            if (next.equals(currentProfile)) return;
            if (!save(false)) {
                switchingProfile = true;
                profileTabs.setSelectedIndex("Player2".equals(currentProfile) ? 1 : 0);
                switchingProfile = false;
                return;
            }
            currentProfile = next;
            config = profileConfigs.get(currentProfile);
            load(config);
            frame.setTitle("Lost Planet SH — " + displayProfileName(currentProfile)
                    + " Launcher and Settings");
        }

        private static String displayProfileName(String profile) {
            return "Player1".equals(profile) ? "Player 1" : "Player 2";
        }

        private JPanel inputPanel() {
            JPanel panel = new JPanel(new BorderLayout(8, 8));
            JPanel top = form();
            addRow(top, 0, "Input device", inputDevice);
            addRow(top, 1, "Control scheme", controlScheme);
            addRow(top, 2, "Orientation", inputOrientation);
            addRow(top, 3, "Preferred controller", selectedController);
            addRow(top, 4, "Analog dead zone", deadZone);
            addRow(top, 5, "Vibration strength", vibration);
            testVibration.addActionListener(event -> testVibration(testVibration));
            addRow(top, 6, "", testVibration);
            JButton recommended = new JButton("Apply Recommended Layout");
            recommended.addActionListener(event -> bindings.applyRecommended());
            JButton guided = new JButton("Guided Remap...");
            guided.addActionListener(event -> guidedRemap());
            JPanel mappingButtons = new JPanel();
            mappingButtons.add(recommended);
            mappingButtons.add(guided);
            addRow(top, 7, "", mappingButtons);
            panel.add(top, BorderLayout.NORTH);
            bindingTable.putClientProperty("terminateEditOnFocusLost", Boolean.TRUE);
            bindingTable.setSelectionMode(ListSelectionModel.SINGLE_SELECTION);
            bindingTable.setFillsViewportHeight(true);
            panel.add(new JScrollPane(bindingTable), BorderLayout.CENTER);
            inputDevice.addActionListener(event -> updateInputContext(false));
            controlScheme.addActionListener(event -> updateInputContext(!loadingInput));
            return panel;
        }

        private void updateInputContext(boolean applyRecommended) {
            String orientationName = String.valueOf(orientation.getSelectedItem());
            inputOrientation.setText(orientationName
                    + ("landscape-left".equals(orientationName) ? " (Default)" : ""));
            boolean controllerMode = "Controller".equals(inputDevice.getSelectedItem());
            selectedController.setEnabled(controllerMode);
            deadZone.setEnabled(controllerMode);
            vibration.setEnabled(controllerMode);
            testVibration.setEnabled(controllerMode);
            bindings.setContext(controllerMode, orientationName,
                    "Type B".equals(controlScheme.getSelectedItem()) ? "type-b" : "type-a",
                    applyRecommended && controllerMode);
        }

        private void guidedRemap() {
            new GuidedMappingSession("Controller".equals(inputDevice.getSelectedItem())).start();
        }

        private final class GuidedMappingSession {
            private final boolean controllerMode;
            private final JDialog dialog = new JDialog(frame, "Guided Input Remapping", false);
            private final JLabel prompt = new JLabel();
            private ControllerRumble controllerCapture;
            private Timer timer;
            private KeyEventDispatcher keyboardDispatcher;
            private Set<String> previousControls = Set.of();
            private boolean armed = true;
            private boolean closed;
            private int index;

            private GuidedMappingSession(boolean controllerMode) {
                this.controllerMode = controllerMode;
            }

            private void start() {
                JPanel content = new JPanel(new BorderLayout(8, 8));
                content.setBorder(BorderFactory.createEmptyBorder(16, 16, 16, 16));
                content.add(prompt, BorderLayout.CENTER);
                JButton skip = new JButton("Skip");
                skip.addActionListener(event -> advance(null));
                JButton cancel = new JButton("Cancel");
                cancel.addActionListener(event -> close());
                JPanel buttons = new JPanel();
                buttons.add(skip);
                buttons.add(cancel);
                content.add(buttons, BorderLayout.SOUTH);
                dialog.setContentPane(content);
                dialog.setMinimumSize(new Dimension(520, 150));
                dialog.pack();
                dialog.setLocationRelativeTo(frame);
                dialog.addWindowListener(new WindowAdapter() {
                    @Override public void windowClosing(WindowEvent event) { close(); }
                });
                updatePrompt();
                if (controllerMode) {
                    controllerCapture = ControllerRumble.open();
                    if (!controllerCapture.supportsInputCapture()) {
                        JOptionPane.showMessageDialog(frame,
                                "Guided controller capture currently requires a directly "
                                        + "connected DualSense controller. Other controllers "
                                        + "can still be assigned in the table.",
                                "Controller Capture Unavailable", JOptionPane.ERROR_MESSAGE);
                        close();
                        return;
                    }
                    timer = new Timer(16, event -> pollController());
                    timer.start();
                } else {
                    keyboardDispatcher = event -> {
                        if (event.getID() != KeyEvent.KEY_PRESSED) return false;
                        String token = keyboardToken(event);
                        if (token == null) return false;
                        advance(token);
                        return true;
                    };
                    KeyboardFocusManager.getCurrentKeyboardFocusManager()
                            .addKeyEventDispatcher(keyboardDispatcher);
                }
                dialog.setVisible(true);
            }

            private void pollController() {
                Set<String> down = controllerCapture.controlsDown(
                        ((Number) deadZone.getValue()).doubleValue());
                if (down.isEmpty()) {
                    armed = true;
                } else if (armed) {
                    down.stream().filter(control -> !previousControls.contains(control))
                            .findFirst().ifPresent(this::advance);
                }
                previousControls = down;
            }

            private void advance(String binding) {
                if (binding != null) bindings.setBinding(index, binding);
                index++;
                armed = false;
                if (index >= InputAction.values().length) {
                    JOptionPane.showMessageDialog(dialog, "Remapping complete.",
                            "Guided Remap", JOptionPane.INFORMATION_MESSAGE);
                    close();
                } else {
                    updatePrompt();
                }
            }

            private void updatePrompt() {
                InputAction action = InputAction.values()[index];
                prompt.setText("<html>Press a " + (controllerMode ? "controller button" : "key")
                        + " for <b>" + BindingModel.phoneButton(action) + "</b> — "
                        + bindings.gameAction(action) + ".<br>Release it before the next prompt.</html>");
                bindingTable.getSelectionModel().setSelectionInterval(index, index);
                bindingTable.scrollRectToVisible(bindingTable.getCellRect(index, 0, true));
            }

            private void close() {
                if (closed) return;
                closed = true;
                if (timer != null) timer.stop();
                if (controllerCapture != null) controllerCapture.close();
                if (keyboardDispatcher != null) {
                    KeyboardFocusManager.getCurrentKeyboardFocusManager()
                            .removeKeyEventDispatcher(keyboardDispatcher);
                }
                dialog.dispose();
            }
        }

        private static String keyboardToken(KeyEvent event) {
            if (event.getKeyChar() == '#') return "#";
            if (event.getKeyChar() == '*') return "*";
            int code = event.getKeyCode();
            if (code >= KeyEvent.VK_A && code <= KeyEvent.VK_Z) {
                return Character.toString((char) ('A' + code - KeyEvent.VK_A));
            }
            if (code >= KeyEvent.VK_0 && code <= KeyEvent.VK_9) {
                return Character.toString((char) ('0' + code - KeyEvent.VK_0));
            }
            if (code >= KeyEvent.VK_NUMPAD0 && code <= KeyEvent.VK_NUMPAD9) {
                return "KP_" + (code - KeyEvent.VK_NUMPAD0);
            }
            return switch (code) {
                case KeyEvent.VK_UP -> "UP";
                case KeyEvent.VK_DOWN -> "DOWN";
                case KeyEvent.VK_LEFT -> "LEFT";
                case KeyEvent.VK_RIGHT -> "RIGHT";
                case KeyEvent.VK_ENTER -> "ENTER";
                case KeyEvent.VK_SPACE -> "SPACE";
                case KeyEvent.VK_ESCAPE -> "ESCAPE";
                case KeyEvent.VK_BACK_SPACE -> "BACKSPACE";
                case KeyEvent.VK_F1 -> "F1";
                case KeyEvent.VK_F2 -> "F2";
                case KeyEvent.VK_MULTIPLY -> "KP_MULTIPLY";
                case KeyEvent.VK_DIVIDE -> "KP_DIVIDE";
                default -> null;
            };
        }

        private void testVibration(JButton button) {
            button.setEnabled(false);
            double strength = ((Number) vibration.getValue()).doubleValue();
            new SwingWorker<String, Void>() {
                @Override
                protected String doInBackground() throws Exception {
                    try (ControllerRumble rumble = ControllerRumble.open()) {
                        if (!rumble.available()) {
                            throw new IOException(rumble.backend());
                        }
                        if (!rumble.set(true, strength)) {
                            throw new IOException(rumble.error());
                        }
                        try {
                            Thread.sleep(1500);
                        } finally {
                            rumble.set(false, 0);
                        }
                        return "Vibration sent through " + rumble.backend();
                    }
                }

                @Override
                protected void done() {
                    button.setEnabled(true);
                    try {
                        JOptionPane.showMessageDialog(frame, get(),
                                "Vibration Test", JOptionPane.INFORMATION_MESSAGE);
                    } catch (Exception exception) {
                        Throwable cause = exception.getCause() == null ? exception : exception.getCause();
                        JOptionPane.showMessageDialog(frame, cause.getMessage(),
                                "Vibration Test Failed", JOptionPane.ERROR_MESSAGE);
                    }
                }
            }.execute();
        }

        private JPanel texturePanel() {
            JPanel panel = new JPanel(new BorderLayout(8, 8));
            JTable table = new JTable(texturePacks);
            table.setSelectionMode(ListSelectionModel.SINGLE_SELECTION);
            panel.add(new JScrollPane(table), BorderLayout.CENTER);
            JButton up = new JButton("Move Up");
            up.addActionListener(event -> texturePacks.move(table.getSelectedRow(), -1));
            JButton down = new JButton("Move Down");
            down.addActionListener(event -> texturePacks.move(table.getSelectedRow(), 1));
            JButton folder = new JButton("Open Texture-Pack Folder");
            folder.addActionListener(event -> open(TexturePackManager.root()));
            JPanel buttons = new JPanel();
            buttons.add(up);
            buttons.add(down);
            buttons.add(folder);
            panel.add(buttons, BorderLayout.SOUTH);
            panel.setBorder(BorderFactory.createEmptyBorder(8, 8, 8, 8));
            return panel;
        }

        private JPanel advancedPanel() {
            JPanel panel = form();
            addRow(panel, 0, "Preferred startup GPU", preferredGpu);
            addRow(panel, 1, "", safeMode);
            addRow(panel, 2, "", diagnostics);
            addRow(panel, 3, "", debugMenu);
            JButton openConfig = new JButton("Open Configuration Folder");
            openConfig.addActionListener(event -> open(NativeConfig.path(currentProfile).getParent()));
            addRow(panel, 4, "", openConfig);
            JButton openLogs = new JButton("Open Diagnostic Log Folder");
            openLogs.addActionListener(event -> open(DiagnosticLog.directory()));
            addRow(panel, 5, "", openLogs);
            JButton reset = new JButton("Reset Settings (keep player ID)");
            reset.addActionListener(event -> {
                if (JOptionPane.showConfirmDialog(frame, "Reset all native settings?",
                        "Confirm Reset", JOptionPane.YES_NO_OPTION) == JOptionPane.YES_OPTION) {
                    NativeConfig defaults = NativeConfig.defaults();
                    config = new NativeConfig(NativeConfig.CURRENT_SCHEMA, config.playerID(),
                            config.displayName(), config.serverBaseURL(), config.locale(),
                            defaults.display(), defaults.input(), defaults.mods(), defaults.online(),
                            defaults.testing(),
                            defaults.advanced());
                    load(config);
                }
            });
            addRow(panel, 6, "", reset);
            return panel;
        }

        private JPanel onlinePanel() {
            JPanel panel = form();
            addRow(panel, 0, "Ranking service URL", serverBaseUrl);
            addRow(panel, 1, "Host IP or hostname", onlineAddress);
            addRow(panel, 2, "TCP port", onlinePort);
            addRow(panel, 3, "", friendlyFire);
            JButton hostServer = new JButton("Start / Monitor Local Server");
            hostServer.addActionListener(event -> {
                try {
                    DirectOnlineClient.ensureLocalServer();
                    JOptionPane.showMessageDialog(frame, DirectOnlineClient.statusSummary(),
                            "Local Server Status", JOptionPane.INFORMATION_MESSAGE);
                } catch (IOException exception) {
                    JOptionPane.showMessageDialog(frame, exception.getMessage(),
                            "Local Server", JOptionPane.ERROR_MESSAGE);
                }
            });
            JButton stopServer = new JButton("Stop Local Server");
            stopServer.addActionListener(event -> {
                stopServer.setEnabled(false);
                new SwingWorker<Boolean, Void>() {
                    @Override
                    protected Boolean doInBackground() throws Exception {
                        return DirectOnlineClient.stopLocalServer();
                    }

                    @Override
                    protected void done() {
                        stopServer.setEnabled(true);
                        try {
                            boolean stopped = get();
                            JOptionPane.showMessageDialog(frame,
                                    stopped ? "Local server stopped."
                                            : "Local server is not running.",
                                    "Local Server", JOptionPane.INFORMATION_MESSAGE);
                        } catch (Exception exception) {
                            Throwable cause = exception.getCause() == null
                                    ? exception : exception.getCause();
                            JOptionPane.showMessageDialog(frame, cause.getMessage(),
                                    "Local Server", JOptionPane.ERROR_MESSAGE);
                        }
                    }
                }.execute();
            });
            JPanel serverControls = new JPanel();
            serverControls.add(hostServer);
            serverControls.add(stopServer);
            addRow(panel, 4, "", serverControls);
            JPanel versus = new JPanel();
            JButton hostVersus = new JButton("Host Versus");
            hostVersus.addActionListener(event -> launchGame("host", "versus"));
            JButton joinVersus = new JButton("Join Versus");
            joinVersus.addActionListener(event -> launchGame("join", "versus"));
            versus.add(hostVersus);
            versus.add(joinVersus);
            addRow(panel, 5, "Versus", versus);
            JPanel coop = new JPanel();
            JButton hostCoop = new JButton("Host Co-op");
            hostCoop.addActionListener(event -> launchGame("host", "coop"));
            JButton joinCoop = new JButton("Join Co-op");
            joinCoop.addActionListener(event -> launchGame("join", "coop"));
            coop.add(hostCoop);
            coop.add(joinCoop);
            addRow(panel, 6, "Campaign co-op", coop);
            JLabel help = new JLabel("<html>The launch button selects the required transport protocol. "
                    + "Then choose Free Matching or Co-op Campaign in Online Play. "
                    + "For a local two-client test, host on Player 1 and join 127.0.0.1 on Player 2.</html>");
            addRow(panel, 7, "", help);
            return panel;
        }

        private JPanel testingPanel() {
            JPanel panel = new JPanel(new BorderLayout(8, 8));
            missionTable.putClientProperty("terminateEditOnFocusLost", Boolean.TRUE);
            missionTable.setFillsViewportHeight(true);
            missionTable.setSelectionMode(ListSelectionModel.SINGLE_SELECTION);
            missionTable.getColumnModel().getColumn(2).setCellEditor(
                    new DefaultCellEditor(new JComboBox<>(MissionTestingModel.RANK_NAMES)));
            panel.add(new JScrollPane(missionTable), BorderLayout.CENTER);
            JButton unlockAll = new JButton("Unlock All");
            unlockAll.addActionListener(event -> missionTesting.setAllAvailable(true));
            JButton minimum = new JButton("Minimum");
            minimum.addActionListener(event -> missionTesting.setAllAvailable(false));
            JButton ranksNone = new JButton("Ranks: None");
            ranksNone.addActionListener(event -> missionTesting.setAllRanks(0));
            JButton ranksS = new JButton("Ranks: S");
            ranksS.addActionListener(event -> missionTesting.setAllRanks(4));
            JPanel controls = new JPanel();
            controls.add(unlockAll);
            controls.add(minimum);
            controls.add(ranksNone);
            controls.add(ranksS);
            controls.add(invincibility);
            controls.add(unlimitedTeng);
            controls.add(unlimitedAmmo);
            panel.add(controls, BorderLayout.SOUTH);
            panel.setBorder(BorderFactory.createEmptyBorder(8, 8, 8, 8));
            return panel;
        }

        private void load(NativeConfig value) {
            loadingInput = true;
            NativeConfig.DisplaySettings display = value.display();
            orientation.setSelectedItem(display.orientation());
            windowMode.setSelectedItem(display.windowMode());
            resolution.setSelectedItem(display.width() + "x" + display.height());
            renderScale.setValue(display.renderScale());
            textureFilter.setSelectedItem(display.textureFilter());
            hudFilter.setSelectedItem(display.hudFilter());
            msaa.setSelectedItem(display.msaa());
            sharpenStrength.setValue(display.sharpenStrength());
            fov.setValue(Math.round(display.fov()));
            monitor.setValue(display.monitor());
            vsync.setSelected(display.vsync());
            updateFramebufferEstimate();
            NativeConfig.InputSettings input = value.input();
            inputDevice.setSelectedItem(input.controllerEnabled() ? "Controller" : "Keyboard");
            controlScheme.setSelectedItem("type-b".equals(input.controlScheme())
                    ? "Type B" : "Type A");
            selectedController.setText(input.selectedController());
            deadZone.setValue(input.deadZone());
            vibration.setValue(input.vibrationStrength());
            bindings.load(input);
            updateInputContext(false);
            loadingInput = false;
            preferredGpu.setText(value.advanced().preferredGpu());
            safeMode.setSelected(value.advanced().safeMode());
            diagnostics.setSelected(value.advanced().diagnostics());
            debugMenu.setSelected(value.advanced().debugMenu());
            serverBaseUrl.setText(value.serverBaseURL());
            onlineAddress.setText(value.online().address());
            onlinePort.setValue(value.online().port());
            friendlyFire.setSelected(value.online().friendlyFire());
            missionTesting.load(value.testing());
            invincibility.setSelected(value.testing().invincibility());
            unlimitedTeng.setSelected(value.testing().unlimitedTeng());
            unlimitedAmmo.setSelected(value.testing().unlimitedAmmo());
            texturePacks.load(value);
        }

        private void updateFramebufferEstimate() {
            try {
                String[] size = String.valueOf(resolution.getSelectedItem())
                        .toLowerCase(java.util.Locale.ROOT).split("x");
                int width = Integer.parseInt(size[0].trim());
                int height = Integer.parseInt(size[1].trim());
                int scale = ((Number) renderScale.getValue()).intValue();
                int outputWidth = "portrait".equals(orientation.getSelectedItem())
                        ? Math.min(width, height) : Math.max(width, height);
                int outputHeight = "portrait".equals(orientation.getSelectedItem())
                        ? Math.max(width, height) : Math.min(width, height);
                framebufferEstimate.setText("3D framebuffer: "
                        + outputWidth * scale + " × " + outputHeight * scale
                        + " (verified at runtime in the diagnostic log)");
            } catch (RuntimeException exception) {
                framebufferEstimate.setText("3D framebuffer: enter a valid WIDTHxHEIGHT");
            }
        }

        private boolean save(boolean notify) {
            try {
                String[] size = String.valueOf(resolution.getSelectedItem()).split("x");
                NativeConfig.DisplaySettings display = new NativeConfig.DisplaySettings(
                        String.valueOf(orientation.getSelectedItem()),
                        String.valueOf(windowMode.getSelectedItem()),
                        Integer.parseInt(size[0]), Integer.parseInt(size[1]),
                        ((Number) renderScale.getValue()).doubleValue(),
                        String.valueOf(textureFilter.getSelectedItem()),
                        String.valueOf(hudFilter.getSelectedItem()),
                        (Integer) msaa.getSelectedItem(),
                        ((Number) sharpenStrength.getValue()).intValue(),
                        ((Number) fov.getValue()).floatValue(),
                        "original", 20,
                        ((Number) monitor.getValue()).intValue(), vsync.isSelected());
                Map<String, NativeConfig.ControllerProfile> profiles =
                        new LinkedHashMap<>(config.input().controllerProfiles());
                String selected = selectedController.getText().trim();
                if (!selected.isBlank() && !"auto".equalsIgnoreCase(selected)) {
                    profiles.put(selected, new NativeConfig.ControllerProfile(
                            ((Number) deadZone.getValue()).doubleValue(),
                            ((Number) vibration.getValue()).doubleValue(), bindings.gamepad()));
                }
                NativeConfig.InputSettings input = new NativeConfig.InputSettings(
                        "Controller".equals(inputDevice.getSelectedItem()),
                        selectedController.getText(),
                        "Type B".equals(controlScheme.getSelectedItem()) ? "type-b" : "type-a",
                        ((Number) deadZone.getValue()).doubleValue(),
                        ((Number) vibration.getValue()).doubleValue(),
                        bindings.keyboard(), bindings.gamepad(), profiles);
                List<String> conflicts = BindingValidator.conflicts(input);
                if (!conflicts.isEmpty()) {
                    throw new IllegalArgumentException("Resolve control conflicts:\n"
                            + String.join("\n", conflicts));
                }
                NativeConfig.OnlineSettings online = new NativeConfig.OnlineSettings(
                        config.online().mode(), config.online().gameMode(),
                        onlineAddress.getText().trim(),
                        ((Number) onlinePort.getValue()).intValue(),
                        friendlyFire.isSelected());
                NativeConfig.TestingSettings testing = new NativeConfig.TestingSettings(
                        missionTesting.availability(), missionTesting.ranks(),
                        invincibility.isSelected(), unlimitedTeng.isSelected(),
                        unlimitedAmmo.isSelected());
                config = config.withDisplay(display).withInput(input)
                        .withMods(new NativeConfig.ModSettings(texturePacks.enabled()))
                        .withNetwork(serverBaseUrl.getText(), online)
                        .withTesting(testing)
                        .withAdvanced(new NativeConfig.AdvancedSettings(preferredGpu.getText(),
                                safeMode.isSelected(), diagnostics.isSelected(), debugMenu.isSelected()));
                config.saveProfile(currentProfile);
                NativeSaveMigrator.applyInstalledProfile(currentProfile, config);
                profileConfigs.put(currentProfile, config);
                if (notify) {
                    JOptionPane.showMessageDialog(frame, "Settings saved to:\n"
                                    + NativeConfig.path(currentProfile),
                            "Lost Planet SH", JOptionPane.INFORMATION_MESSAGE);
                }
                return true;
            } catch (Exception exception) {
                JOptionPane.showMessageDialog(frame, exception.getMessage(),
                        "Could Not Save Settings", JOptionPane.ERROR_MESSAGE);
                return false;
            }
        }

        private void launchGame(String matchMode, String protocol) {
            try {
                if (!save(false)) return;
                if ("join".equals(matchMode) && onlineAddress.getText().isBlank()) {
                    throw new IOException("Joining requires a host IP address or hostname.");
                }
                if ("host".equals(matchMode)) {
                    DirectOnlineClient.ensureLocalServer();
                }
                String appPath = System.getProperty("jpackage.app-path");
                if (appPath == null) {
                    throw new IOException("Launch the game directly when running from the development JAR.");
                }
                var executable = java.nio.file.Path.of(appPath);
                new ProcessBuilder(executable.toString(), "--run-game",
                        "--profile=" + currentProfile,
                        "--match=" + matchMode,
                        "--game-mode=" + protocol,
                        "--address=" + onlineAddress.getText().trim(),
                        "--port=" + onlinePort.getValue()).start();
            } catch (IOException exception) {
                JOptionPane.showMessageDialog(frame, exception.getMessage(),
                        "Could Not Launch Game", JOptionPane.ERROR_MESSAGE);
            }
        }

        private void launchLocalPair(String protocol, JButton source) {
            if (localPairStarting || !save(false)) {
                return;
            }
            final Path executable;
            try {
                executable = installedExecutable();
            } catch (IOException exception) {
                showLaunchError(exception);
                return;
            }
            localPairStarting = true;
            source.setEnabled(false);
            new SwingWorker<Void, Void>() {
                @Override
                protected Void doInBackground() throws Exception {
                    DirectOnlineClient.ensureLocalServer();
                    startGame(executable, "Player1", "host", protocol, "127.0.0.1", 27020);
                    if (!DirectOnlineClient.waitForHost(protocol, Duration.ofSeconds(10))) {
                        throw new IOException("Player 1 did not register the " + protocol
                                + " host within 10 seconds. Check the newest diagnostic log.");
                    }
                    startGame(executable, "Player2", "join", protocol, "127.0.0.1", 27020);
                    return null;
                }

                @Override
                protected void done() {
                    localPairStarting = false;
                    source.setEnabled(true);
                    try {
                        get();
                        JOptionPane.showMessageDialog(frame,
                                "Player 1 and Player 2 launched with independent profiles.\n"
                                        + ("versus".equals(protocol)
                                        ? "In both games choose Online Play > POINTS DUEL."
                                        : "In both games choose Online Play > CO-OP CAMPAIGN and the same mission."),
                                "Local " + ("versus".equals(protocol) ? "Versus" : "Co-op"),
                                JOptionPane.INFORMATION_MESSAGE);
                    } catch (Exception exception) {
                        Throwable cause = exception.getCause() == null ? exception : exception.getCause();
                        showLaunchError(cause);
                    }
                }
            }.execute();
        }

        private static Path installedExecutable() throws IOException {
            String appPath = System.getProperty("jpackage.app-path", "").trim();
            if (appPath.isEmpty()) {
                throw new IOException("Launch the installed application to start local games.");
            }
            return Path.of(appPath);
        }

        private static Process startGame(Path executable, String profile, String matchMode,
                                         String protocol, String address, int port) throws IOException {
            return new ProcessBuilder(executable.toString(), "--run-game",
                    "--profile=" + profile,
                    "--match=" + matchMode,
                    "--game-mode=" + protocol,
                    "--address=" + address,
                    "--port=" + port).start();
        }

        private void showLaunchError(Throwable exception) {
            JOptionPane.showMessageDialog(frame, exception.getMessage(),
                    "Could Not Launch Game", JOptionPane.ERROR_MESSAGE);
        }

        private static JPanel form() {
            JPanel panel = new JPanel(new GridBagLayout());
            panel.setBorder(BorderFactory.createEmptyBorder(16, 16, 16, 16));
            return panel;
        }

        private static void addRow(JPanel panel, int row, String label, java.awt.Component component) {
            GridBagConstraints left = new GridBagConstraints();
            left.gridx = 0;
            left.gridy = row;
            left.anchor = GridBagConstraints.LINE_END;
            left.insets = new Insets(6, 6, 6, 12);
            panel.add(new JLabel(label), left);
            GridBagConstraints right = new GridBagConstraints();
            right.gridx = 1;
            right.gridy = row;
            right.weightx = 1;
            right.fill = GridBagConstraints.HORIZONTAL;
            right.insets = new Insets(6, 6, 6, 6);
            panel.add(component, right);
        }

        private static void open(java.nio.file.Path path) {
            try {
                Files.createDirectories(path);
                Desktop.getDesktop().open(path.toFile());
            } catch (IOException ignored) {
            }
        }
    }

    private static final class MissionTestingModel extends AbstractTableModel {
        private static final String[] RANK_NAMES = {"None", "C", "B", "A", "S"};
        private static final int[] MISSION_TOTALS = {4, 3, 4, 4, 5, 4, 6, 6};
        private final List<Boolean> availability = new ArrayList<>();
        private final List<Integer> ranks = new ArrayList<>();

        private MissionTestingModel() {
            load(NativeConfig.TestingSettings.defaults());
        }

        void load(NativeConfig.TestingSettings settings) {
            availability.clear();
            availability.addAll(settings.missionAvailability());
            ranks.clear();
            ranks.addAll(settings.missionRanks());
            fireTableDataChanged();
        }

        List<Boolean> availability() { return List.copyOf(availability); }
        List<Integer> ranks() { return List.copyOf(ranks); }

        void setAllAvailable(boolean value) {
            for (int index = 0; index < availability.size(); index++) {
                availability.set(index, index == 0 || value);
            }
            fireTableDataChanged();
        }

        void setAllRanks(int rank) {
            for (int index = 0; index < ranks.size(); index++) ranks.set(index, rank);
            fireTableDataChanged();
        }

        private static String missionName(int target) {
            int index = 0;
            for (int area = 0; area < MISSION_TOTALS.length; area++) {
                for (int mission = 0; mission < MISSION_TOTALS[area]; mission++) {
                    if (index++ == target) {
                        return String.format("AREA-%02d / MISSION-%02d", area + 1, mission + 1);
                    }
                }
            }
            return "MISSION-" + (target + 1);
        }

        @Override public int getRowCount() { return NativeConfig.TestingSettings.MISSION_COUNT; }
        @Override public int getColumnCount() { return 3; }
        @Override public String getColumnName(int column) {
            return new String[]{"Mission", "Available", "Best Rank"}[column];
        }
        @Override public Class<?> getColumnClass(int column) {
            return column == 1 ? Boolean.class : String.class;
        }
        @Override public Object getValueAt(int row, int column) {
            return switch (column) {
                case 0 -> missionName(row);
                case 1 -> availability.get(row);
                default -> RANK_NAMES[ranks.get(row)];
            };
        }
        @Override public boolean isCellEditable(int row, int column) {
            return column == 2 || column == 1 && row != 0;
        }
        @Override public void setValueAt(Object value, int row, int column) {
            if (column == 1) {
                boolean selected = Boolean.TRUE.equals(value);
                if (selected) {
                    for (int index = 0; index <= row; index++) availability.set(index, true);
                } else {
                    for (int index = row; index < availability.size(); index++) {
                        availability.set(index, false);
                    }
                    availability.set(0, true);
                }
                fireTableRowsUpdated(0, availability.size() - 1);
            } else if (column == 2) {
                int rank = java.util.Arrays.asList(RANK_NAMES).indexOf(String.valueOf(value));
                ranks.set(row, Math.max(0, rank));
                fireTableRowsUpdated(row, row);
            }
        }
    }

    private static final class BindingModel extends AbstractTableModel {
        private final List<Row> rows = new ArrayList<>();
        private boolean controllerMode = true;
        private String orientation = "landscape-left";
        private String controlScheme = "type-a";

        private BindingModel() {
            for (InputAction action : InputAction.values()) {
                rows.add(new Row(action, "", ""));
            }
        }

        void load(NativeConfig.InputSettings settings) {
            for (int index = 0; index < rows.size(); index++) {
                InputAction action = rows.get(index).action;
                rows.set(index, new Row(action,
                        settings.keyboardBindings().get(action.name()),
                        settings.gamepadBindings().get(action.name())));
            }
            fireTableDataChanged();
        }

        void setContext(boolean controllerMode, String orientation,
                        String controlScheme, boolean applyRecommended) {
            this.controllerMode = controllerMode;
            this.orientation = orientation;
            this.controlScheme = controlScheme;
            if (applyRecommended) {
                applyRecommended();
            } else {
                fireTableStructureChanged();
            }
        }

        void applyRecommended() {
            Map<String, String> values = controllerMode
                    ? recommendedController(orientation, controlScheme)
                    : NativeConfig.InputSettings.defaults().keyboardBindings();
            for (int index = 0; index < rows.size(); index++) {
                Row row = rows.get(index);
                String binding = values.get(row.action.name());
                rows.set(index, controllerMode
                        ? new Row(row.action, row.keyboard, binding)
                        : new Row(row.action, binding, row.gamepad));
            }
            fireTableStructureChanged();
        }

        void setBinding(int index, String binding) {
            Row row = rows.get(index);
            rows.set(index, controllerMode
                    ? new Row(row.action, row.keyboard, binding)
                    : new Row(row.action, binding, row.gamepad));
            fireTableRowsUpdated(index, index);
        }

        Map<String, String> keyboard() {
            Map<String, String> result = new LinkedHashMap<>();
            rows.forEach(row -> result.put(row.action.name(), row.keyboard));
            return result;
        }

        Map<String, String> gamepad() {
            Map<String, String> result = new LinkedHashMap<>();
            rows.forEach(row -> result.put(row.action.name(), row.gamepad));
            return result;
        }

        @Override public int getRowCount() { return rows.size(); }
        @Override public int getColumnCount() { return 3; }
        @Override public String getColumnName(int column) {
            return new String[]{"Phone button", "In-game action",
                    controllerMode ? "Controller button" : "Keyboard key"}[column];
        }
        @Override public Object getValueAt(int row, int column) {
            Row value = rows.get(row);
            return switch (column) {
                case 0 -> phoneButton(value.action);
                case 1 -> gameAction(value.action);
                default -> controllerMode ? value.gamepad : value.keyboard;
            };
        }
        @Override public boolean isCellEditable(int row, int column) { return column == 2; }
        @Override public void setValueAt(Object value, int row, int column) {
            Row current = rows.get(row);
            rows.set(row, controllerMode
                    ? new Row(current.action, current.keyboard, String.valueOf(value))
                    : new Row(current.action, String.valueOf(value), current.gamepad));
        }

        String gameAction(InputAction action) {
            if (action == InputAction.UP || action == InputAction.DOWN
                    || action == InputAction.LEFT || action == InputAction.RIGHT) return "Move";
            if (action == InputAction.SELECT) return "Attack / Inspect / Confirm";
            if (action == InputAction.CLEAR) return "Phone Clear";
            if (action == InputAction.SOFT_1) return "Back / Open Menu";
            if (action == InputAction.SOFT_2) return "Swap / Pick Up Weapon";
            boolean typeB = "type-b".equals(controlScheme);
            return switch (orientation) {
                case "portrait" -> portraitAction(action, typeB);
                case "landscape-right" -> landscapeRightAction(action, typeB);
                default -> landscapeLeftAction(action, typeB);
            };
        }

        static String phoneButton(InputAction action) {
            return switch (action) {
                case UP -> "D-Pad Up";
                case DOWN -> "D-Pad Down";
                case LEFT -> "D-Pad Left";
                case RIGHT -> "D-Pad Right";
                case SELECT -> "Confirm";
                case CLEAR -> "Clear";
                case SOFT_1 -> "L Soft Key";
                case SOFT_2 -> "R Soft Key";
                case DIGIT_0 -> "0";
                case DIGIT_1 -> "1";
                case DIGIT_2 -> "2";
                case DIGIT_3 -> "3";
                case DIGIT_4 -> "4";
                case DIGIT_5 -> "5";
                case DIGIT_6 -> "6";
                case DIGIT_7 -> "7";
                case DIGIT_8 -> "8";
                case DIGIT_9 -> "9";
                case ASTERISK -> "*";
                case POUND -> "#";
            };
        }

        private static String landscapeLeftAction(InputAction action, boolean typeB) {
            return typeB ? switch (action) {
                case DIGIT_0 -> "Toggle Aim";
                case DIGIT_2 -> "Turn Left";
                case DIGIT_4 -> "Change Mode";
                case DIGIT_5 -> "Quick Turn";
                case DIGIT_6 -> "Move Camera";
                case DIGIT_7 -> "Reload";
                case DIGIT_8 -> "Turn Right";
                case DIGIT_9 -> "Anchor";
                case ASTERISK -> "Grenade";
                case POUND -> "Attack / Inspect";
                default -> "Unused by Type B";
            } : switch (action) {
                case DIGIT_0 -> "Attack / Inspect";
                case DIGIT_5 -> "Grenade";
                case DIGIT_6 -> "Change Mode";
                case DIGIT_7 -> "Quick Turn";
                case DIGIT_8 -> "Reload";
                case DIGIT_9 -> "Toggle Aim";
                case ASTERISK -> "Anchor";
                case POUND -> "Move Camera";
                default -> "Unused by Type A";
            };
        }

        private static String portraitAction(InputAction action, boolean typeB) {
            return typeB ? switch (action) {
                case DIGIT_0 -> "Reload";
                case DIGIT_1 -> "Move Camera";
                case DIGIT_2 -> "Change Mode";
                case DIGIT_3 -> "Anchor";
                case DIGIT_4 -> "Turn Left";
                case DIGIT_5 -> "Quick Turn";
                case DIGIT_6 -> "Turn Right";
                case DIGIT_7, DIGIT_9 -> "Attack / Inspect";
                case DIGIT_8 -> "Toggle Aim";
                case POUND -> "Grenade";
                default -> "Unused by Type B";
            } : switch (action) {
                case DIGIT_0 -> "Reload";
                case DIGIT_1, DIGIT_3 -> "Move Camera";
                case DIGIT_2 -> "Toggle Aim";
                case DIGIT_4, DIGIT_6 -> "Change Mode";
                case DIGIT_5 -> "Grenade";
                case DIGIT_7, DIGIT_9 -> "Attack / Inspect";
                case DIGIT_8 -> "Quick Turn";
                case ASTERISK, POUND -> "Anchor";
                default -> "Unused by Type A";
            };
        }

        private static String landscapeRightAction(InputAction action, boolean typeB) {
            return typeB ? switch (action) {
                case DIGIT_0 -> "Toggle Aim";
                case DIGIT_2 -> "Turn Right";
                case DIGIT_4 -> "Move Camera";
                case DIGIT_5 -> "Quick Turn";
                case DIGIT_6 -> "Change Mode";
                case DIGIT_7 -> "Anchor";
                case DIGIT_8 -> "Turn Left";
                case DIGIT_9 -> "Reload";
                case ASTERISK -> "Attack / Inspect";
                case POUND -> "Grenade";
                default -> "Unused by Type B";
            } : switch (action) {
                case DIGIT_0 -> "Attack / Inspect";
                case DIGIT_4 -> "Change Mode";
                case DIGIT_5 -> "Grenade";
                case DIGIT_7 -> "Toggle Aim";
                case DIGIT_8 -> "Reload";
                case DIGIT_9 -> "Quick Turn";
                case ASTERISK -> "Move Camera";
                case POUND -> "Anchor";
                default -> "Unused by Type A";
            };
        }

        private static Map<String, String> recommendedController(String orientation,
                                                                  String scheme) {
            Map<String, String> result = new LinkedHashMap<>();
            result.put("UP", "DPAD_UP|LEFT_Y_NEGATIVE");
            result.put("DOWN", "DPAD_DOWN|LEFT_Y_POSITIVE");
            result.put("LEFT", "DPAD_LEFT|LEFT_X_NEGATIVE");
            result.put("RIGHT", "DPAD_RIGHT|LEFT_X_POSITIVE");
            result.put("SELECT", "CROSS|START");
            result.put("CLEAR", "TOUCHPAD");
            result.put("SOFT_1", "L3|SELECT");
            result.put("SOFT_2", "CIRCLE");
            if ("landscape-left".equals(orientation) && "type-b".equals(scheme)) {
                putDigits(result, "GUIDE", "RIGHT_Y_NEGATIVE", "RIGHT_X_NEGATIVE",
                        "RIGHT_Y_POSITIVE", "L2", "TRIANGLE", "R3", "SQUARE",
                        "RIGHT_X_POSITIVE", "L1", "R1", "R2");
            } else if ("landscape-right".equals(orientation) && "type-b".equals(scheme)) {
                putDigits(result, "GUIDE", "RIGHT_Y_NEGATIVE", "RIGHT_X_POSITIVE",
                        "RIGHT_Y_POSITIVE", "R3", "TRIANGLE", "L2", "L1",
                        "RIGHT_X_NEGATIVE", "SQUARE", "R2", "R1");
            } else if ("landscape-right".equals(orientation)) {
                putDigits(result, "R2", "RIGHT_Y_NEGATIVE", "RIGHT_Y_POSITIVE",
                        "RIGHT_X_NEGATIVE", "L2", "R1", "RIGHT_X_POSITIVE", "GUIDE",
                        "SQUARE", "TRIANGLE", "R3", "L1");
            } else if ("portrait".equals(orientation) && "type-b".equals(scheme)) {
                putDigits(result, "SQUARE", "R3", "L2", "L1", "RIGHT_X_NEGATIVE",
                        "TRIANGLE", "RIGHT_X_POSITIVE", "R2", "GUIDE",
                        "RIGHT_Y_NEGATIVE", "RIGHT_Y_POSITIVE", "R1");
            } else if ("portrait".equals(orientation)) {
                putDigits(result, "SQUARE", "RIGHT_Y_NEGATIVE", "GUIDE",
                        "RIGHT_Y_POSITIVE", "RIGHT_X_NEGATIVE", "R1", "L2", "R2",
                        "TRIANGLE", "R3", "L1", "RIGHT_X_POSITIVE");
            } else {
                putDigits(result, "R2", "RIGHT_Y_NEGATIVE", "RIGHT_Y_POSITIVE",
                        "RIGHT_X_NEGATIVE", "RIGHT_X_POSITIVE", "R1", "L2", "TRIANGLE",
                        "SQUARE", "GUIDE", "L1", "R3");
            }
            return result;
        }

        private static void putDigits(Map<String, String> result, String zero, String one,
                                      String two, String three, String four, String five,
                                      String six, String seven, String eight, String nine,
                                      String asterisk, String pound) {
            String[] values = {zero, one, two, three, four, five, six, seven, eight, nine};
            for (int digit = 0; digit < values.length; digit++) {
                result.put("DIGIT_" + digit, values[digit]);
            }
            result.put("ASTERISK", asterisk);
            result.put("POUND", pound);
        }

        private record Row(InputAction action, String keyboard, String gamepad) {
        }
    }

    private static final class TexturePackModel extends AbstractTableModel {
        private final List<PackRow> rows = new ArrayList<>();

        private TexturePackModel(NativeConfig config) {
            load(config);
        }

        void load(NativeConfig config) {
            rows.clear();
            Map<String, TexturePackManager.TexturePack> packs = new LinkedHashMap<>();
            TexturePackManager.discover().forEach(pack -> packs.put(pack.id(), pack));
            for (String id : config.mods().enabledTexturePacks()) {
                TexturePackManager.TexturePack pack = packs.remove(id);
                if (pack != null) rows.add(new PackRow(true, pack));
            }
            packs.values().forEach(pack -> rows.add(new PackRow(false, pack)));
            fireTableDataChanged();
        }

        List<String> enabled() {
            return rows.stream().filter(PackRow::enabled).map(row -> row.pack.id()).toList();
        }

        void move(int row, int direction) {
            int target = row + direction;
            if (row < 0 || target < 0 || target >= rows.size()) return;
            PackRow value = rows.remove(row);
            rows.add(target, value);
            fireTableDataChanged();
        }

        @Override public int getRowCount() { return rows.size(); }
        @Override public int getColumnCount() { return 5; }
        @Override public String getColumnName(int column) {
            return new String[]{"Enabled", "ID", "Name", "Version", "Replacements"}[column];
        }
        @Override public Class<?> getColumnClass(int column) { return column == 0 ? Boolean.class : Object.class; }
        @Override public Object getValueAt(int row, int column) {
            PackRow value = rows.get(row);
            return switch (column) {
                case 0 -> value.enabled;
                case 1 -> value.pack.id();
                case 2 -> value.pack.name();
                case 3 -> value.pack.version();
                default -> value.pack.replacementCount();
            };
        }
        @Override public boolean isCellEditable(int row, int column) { return column == 0; }
        @Override public void setValueAt(Object value, int row, int column) {
            PackRow current = rows.get(row);
            rows.set(row, new PackRow(Boolean.TRUE.equals(value), current.pack));
        }

        private record PackRow(boolean enabled, TexturePackManager.TexturePack pack) {
        }
    }
}

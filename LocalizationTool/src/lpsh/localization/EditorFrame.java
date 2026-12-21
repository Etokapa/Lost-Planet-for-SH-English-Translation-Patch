package lpsh.localization;

import javax.swing.BorderFactory;
import javax.swing.JButton;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JPanel;
import javax.swing.JScrollPane;
import javax.swing.JSplitPane;
import javax.swing.JTable;
import javax.swing.JTextArea;
import javax.swing.JTextField;
import javax.swing.RowFilter;
import javax.swing.SwingUtilities;
import javax.swing.event.DocumentEvent;
import javax.swing.event.DocumentListener;
import javax.swing.table.AbstractTableModel;
import javax.swing.table.TableRowSorter;
import java.awt.BorderLayout;
import java.awt.Color;
import java.awt.Dimension;
import java.awt.Font;
import java.awt.GridLayout;
import java.nio.ByteBuffer;
import java.nio.CharBuffer;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.CharsetEncoder;
import java.nio.charset.CodingErrorAction;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;

final class EditorFrame extends JFrame {
    private final Path catalogPath;
    private final String locale;
    private final Catalog catalog;
    private final List<Message> rows;
    private final MessageTableModel model;
    private final JTable table;
    private final JTextArea source = new JTextArea();
    private final JTextArea translation = new JTextArea();
    private final JLabel status = new JLabel(" ");
    private final JButton autoWrap = new JButton("Auto-wrap MDT");
    private boolean loadingSelection;

    EditorFrame(Path catalogPath, String locale, Catalog catalog) {
        super("Lost Planet Localization — " + locale);
        this.catalogPath = catalogPath;
        this.locale = locale;
        this.catalog = catalog;
        this.rows = new ArrayList<>(catalog.messages());
        this.model = new MessageTableModel(rows);
        this.table = new JTable(model);
        buildUi();
    }

    private void buildUi() {
        setDefaultCloseOperation(JFrame.DISPOSE_ON_CLOSE);
        setMinimumSize(new Dimension(1050, 680));
        setSize(1280, 780);

        JTextField search = new JTextField();
        search.setToolTipText("Filter by key, source, or translation");
        JButton save = new JButton("Save PO");
        JButton validate = new JButton("Validate");
        JPanel toolbar = new JPanel(new BorderLayout(8, 0));
        toolbar.setBorder(BorderFactory.createEmptyBorder(8, 8, 8, 8));
        toolbar.add(new JLabel("Search:"), BorderLayout.WEST);
        toolbar.add(search, BorderLayout.CENTER);
        JPanel actions = new JPanel();
        autoWrap.setEnabled(false);
        autoWrap.setToolTipText("Wrap this translation at 24 characters; keep manual breaks and flag more than five rows");
        actions.add(autoWrap);
        actions.add(validate);
        actions.add(save);
        toolbar.add(actions, BorderLayout.EAST);

        TableRowSorter<MessageTableModel> sorter = new TableRowSorter<>(model);
        table.setRowSorter(sorter);
        table.setSelectionMode(javax.swing.ListSelectionModel.SINGLE_SELECTION);
        table.getColumnModel().getColumn(0).setPreferredWidth(360);
        table.getColumnModel().getColumn(1).setPreferredWidth(100);
        table.getColumnModel().getColumn(2).setPreferredWidth(460);

        source.setEditable(false);
        source.setLineWrap(true);
        source.setWrapStyleWord(true);
        source.setFont(new Font(Font.MONOSPACED, Font.PLAIN, 14));
        translation.setLineWrap(true);
        translation.setWrapStyleWord(true);
        translation.setFont(new Font(Font.MONOSPACED, Font.PLAIN, 14));
        JPanel editors = new JPanel(new GridLayout(1, 2, 8, 0));
        editors.setBorder(BorderFactory.createEmptyBorder(8, 8, 8, 8));
        editors.add(titled("Source", source));
        editors.add(titled("Translation", translation));

        JSplitPane split = new JSplitPane(JSplitPane.VERTICAL_SPLIT, new JScrollPane(table), editors);
        split.setResizeWeight(0.62);

        status.setBorder(BorderFactory.createEmptyBorder(6, 10, 8, 10));
        add(toolbar, BorderLayout.NORTH);
        add(split, BorderLayout.CENTER);
        add(status, BorderLayout.SOUTH);

        search.getDocument().addDocumentListener((SimpleDocumentListener) () -> {
            String value = search.getText().trim();
            sorter.setRowFilter(value.isEmpty() ? null : RowFilter.regexFilter("(?i)" + java.util.regex.Pattern.quote(value)));
        });
        table.getSelectionModel().addListSelectionListener(event -> {
            if (!event.getValueIsAdjusting()) loadSelected();
        });
        translation.getDocument().addDocumentListener((SimpleDocumentListener) this::updateTranslation);
        save.addActionListener(event -> saveCatalog());
        validate.addActionListener(event -> showValidation());
        autoWrap.addActionListener(event -> translation.setText(MdtWrap.wrap(translation.getText(), 24)));
        if (!rows.isEmpty()) table.setRowSelectionInterval(0, 0);
    }

    private JPanel titled(String title, JTextArea area) {
        JPanel panel = new JPanel(new BorderLayout());
        panel.setBorder(BorderFactory.createTitledBorder(title));
        panel.add(new JScrollPane(area), BorderLayout.CENTER);
        return panel;
    }

    private void loadSelected() {
        int view = table.getSelectedRow();
        if (view < 0) { autoWrap.setEnabled(false); return; }
        int row = table.convertRowIndexToModel(view);
        Message message = rows.get(row);
        loadingSelection = true;
        source.setText(message.source().isEmpty() ? "No Japanese counterpart for this added translation row." : message.source());
        translation.setText(message.translation());
        loadingSelection = false;
        updateStatus(message);
    }

    private void updateTranslation() {
        if (loadingSelection) return;
        int view = table.getSelectedRow();
        if (view < 0) return;
        int row = table.convertRowIndexToModel(view);
        Message updated = rows.get(row).withTranslation(translation.getText());
        rows.set(row, updated);
        catalog.put(updated);
        model.fireTableRowsUpdated(row, row);
        updateStatus(updated);
    }

    private void updateStatus(Message message) {
        String value = message.resolved();
        String encoding;
        int byteCount = 0;
        try {
            CharsetEncoder encoder = ResourceCompiler.CP932.newEncoder()
                    .onMalformedInput(CodingErrorAction.REPORT)
                    .onUnmappableCharacter(CodingErrorAction.REPORT);
            ByteBuffer bytes = encoder.encode(CharBuffer.wrap(value));
            byteCount = bytes.remaining();
            encoding = "CP932: " + byteCount + " bytes";
        } catch (CharacterCodingException exception) {
            encoding = "CP932: NOT ENCODABLE";
        }
        String[] lines = message.format().equals("mdt") ? value.split("\\|", -1) : new String[]{value};
        int widest = 0;
        for (String line : lines) widest = Math.max(widest, line.codePointCount(0, line.length()));
        boolean overflow = (message.maxLines() > 0 && lines.length > message.maxLines())
                || (message.maxColumns() > 0 && widest > message.maxColumns());
        autoWrap.setEnabled(message.format().equals("mdt") && !message.translation().isEmpty());
        String flags = flags(message);
        status.setText(message.key() + "  |  " + encoding + "  |  lines " + lines.length
                + "/" + limit(message.maxLines()) + "  |  widest " + widest + "/" + limit(message.maxColumns())
                + (overflow ? "  |  OVERFLOW" : "") + (flags.isEmpty() ? "" : "  |  " + flags));
        status.setForeground(overflow || encoding.contains("NOT") || flags.contains("MALFORMED")
                ? new Color(180, 30, 30)
                : flags.contains("JAPANESE") ? new Color(180, 105, 15) : new Color(25, 110, 45));
    }

    private static String limit(int value) {
        return value <= 0 ? "—" : Integer.toString(value);
    }

    private void saveCatalog() {
        try {
            catalog.write(catalogPath, locale);
            status.setText("Saved " + catalogPath);
            status.setForeground(new Color(25, 110, 45));
        } catch (Exception exception) {
            status.setText("Save failed: " + exception.getMessage());
            status.setForeground(new Color(180, 30, 30));
        }
    }

    private void showValidation() {
        List<String> problems = new ResourceCompiler().validate(catalog);
        if (problems.isEmpty()) {
            status.setText("Validation passed: " + catalog.size() + " messages");
            status.setForeground(new Color(25, 110, 45));
        } else {
            status.setText("Validation found " + problems.size() + " issue(s); first: " + problems.getFirst());
            status.setForeground(new Color(180, 30, 30));
        }
    }

    private static final class MessageTableModel extends AbstractTableModel {
        private final List<Message> rows;
        private final String[] columns = {"Context", "Format", "Source", "Translation", "Flags"};

        private MessageTableModel(List<Message> rows) {
            this.rows = rows;
        }

        @Override public int getRowCount() { return rows.size(); }
        @Override public int getColumnCount() { return columns.length; }
        @Override public String getColumnName(int column) { return columns[column]; }
        @Override public Object getValueAt(int row, int column) {
            Message message = rows.get(row);
            return switch (column) {
                case 0 -> message.key();
                case 1 -> message.format();
                case 2 -> message.source().replace('\n', ' ');
                case 3 -> message.translation().replace('\n', ' ');
                default -> flags(message);
            };
        }
    }

    private static String flags(Message message) {
        List<String> result = new ArrayList<>();
        if (malformed(message.source()) || malformed(message.resolved())) {
            result.add("MALFORMED ENCODING");
        }
        if (message.resolved().codePoints().anyMatch(EditorFrame::isJapanese)) {
            result.add("JAPANESE REMAINS");
        }
        return String.join(", ", result);
    }

    private static boolean malformed(String value) {
        return value.codePoints().anyMatch(EditorFrame::malformedCodePoint);
    }

    static boolean malformedCodePoint(int codePoint) {
        return codePoint == 0xfffd || codePoint == 0
                || (Character.isISOControl(codePoint) && codePoint != '\n'
                && codePoint != '\r' && codePoint != '\t');
    }

    private static boolean isJapanese(int codePoint) {
        Character.UnicodeScript script = Character.UnicodeScript.of(codePoint);
        return script == Character.UnicodeScript.HIRAGANA
                || script == Character.UnicodeScript.KATAKANA
                || script == Character.UnicodeScript.HAN;
    }

    @FunctionalInterface
    private interface SimpleDocumentListener extends DocumentListener {
        void update();
        @Override default void insertUpdate(DocumentEvent event) { update(); }
        @Override default void removeUpdate(DocumentEvent event) { update(); }
        @Override default void changedUpdate(DocumentEvent event) { update(); }
    }

    static void open(Path catalogPath, String locale, Catalog catalog) {
        SwingUtilities.invokeLater(() -> new EditorFrame(catalogPath, locale, catalog).setVisible(true));
    }
}

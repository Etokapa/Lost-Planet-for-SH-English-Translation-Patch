package lpsh.localization;

final class MdtWrapTest {
    private static void check(String expected, String actual) {
        if (!expected.equals(actual)) throw new AssertionError("Expected " + expected + "; got " + actual);
    }

    public static void main(String[] args) {
        check("|Already fits||Next|", MdtWrap.wrap("|Already fits||Next|", 24));
        check("Keep this|Here is a line with more|words to wrap", MdtWrap.wrap("Keep this\r\nHere is a line with more words to wrap", 24));
        check("A🙂|B🙂|C", MdtWrap.wrap("A🙂B🙂C", 2));
        check("first|second|third|fourth|fifth|sixth|last", MdtWrap.wrap("first|second|third|fourth|fifth|sixth last", 6));
        check("short|Next", MdtWrap.wrap("short       |Next", 6));
    }
}

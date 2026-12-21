package com.docomostar.io;

import javax.microedition.io.StreamConnection;
import java.io.IOException;

/**
 * Clean-room declaration of the public Star peer-socket surface used by titles.
 */
public interface SocketConnection extends StreamConnection {
    @Override
    void close() throws IOException;

    void connect() throws IOException;

    void connect(String address, int port) throws IOException;

    void listen(String address, int port) throws IOException;

    void openRemotePort() throws IOException;

    String getAddress();

    int getPort();

    String getLocalAddress();

    int getLocalPort();
}

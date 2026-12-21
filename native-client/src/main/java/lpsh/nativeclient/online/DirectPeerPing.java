package lpsh.nativeclient.online;

import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.EOFException;
import java.io.IOException;
import java.net.InetSocketAddress;
import java.net.Socket;

/**
 * Side-channel heartbeat for legacy Versus. It leaves the original one-byte
 * handshake and 32-byte game frames untouched.
 */
public final class DirectPeerPing implements AutoCloseable {
    private static final int CONTROL_PREFIX = 0x7f;
    private static final int PING = 1;
    private static final int PONG = 2;

    private final Socket socket = new Socket();
    private final DataInputStream input;
    private final DataOutputStream output;
    private volatile boolean closed;
    private volatile double pingMillis = Double.NaN;

    public DirectPeerPing(String host, int port, int player) throws IOException {
        socket.connect(new InetSocketAddress(host, port), 10_000);
        socket.setTcpNoDelay(true);
        input = new DataInputStream(socket.getInputStream());
        output = new DataOutputStream(socket.getOutputStream());
        output.writeByte(CONTROL_PREFIX);
        output.writeByte(player);
        output.flush();
        Thread.ofVirtual().name("lpsh-versus-ping-reader-p" + player).start(this::readLoop);
        Thread.ofVirtual().name("lpsh-versus-ping-writer-p" + player).start(this::writeLoop);
    }

    public double pingMillis() {
        return pingMillis;
    }

    private void readLoop() {
        try {
            while (!closed) {
                int type = input.read();
                if (type < 0) {
                    throw new EOFException();
                }
                long timestamp = input.readLong();
                if (type == PING) {
                    send(PONG, timestamp);
                } else if (type == PONG) {
                    double current = Math.max(0L, System.nanoTime() - timestamp) / 1_000_000d;
                    pingMillis = Double.isFinite(pingMillis)
                            ? pingMillis * 0.7d + current * 0.3d : current;
                } else {
                    throw new IOException("invalid direct heartbeat");
                }
            }
        } catch (IOException ignored) {
            close();
        }
    }

    private void writeLoop() {
        try {
            while (!closed) {
                send(PING, System.nanoTime());
                Thread.sleep(500L);
            }
        } catch (IOException ignored) {
            close();
        } catch (InterruptedException interrupted) {
            Thread.currentThread().interrupt();
            close();
        }
    }

    private void send(int type, long timestamp) throws IOException {
        synchronized (output) {
            if (closed) {
                throw new IOException("heartbeat is closed");
            }
            output.writeByte(type);
            output.writeLong(timestamp);
            output.flush();
        }
    }

    @Override
    public void close() {
        if (closed) {
            return;
        }
        closed = true;
        try {
            socket.close();
        } catch (IOException ignored) {
        }
    }
}

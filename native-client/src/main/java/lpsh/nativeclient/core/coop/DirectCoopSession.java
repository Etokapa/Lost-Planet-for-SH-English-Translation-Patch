package lpsh.nativeclient.core.coop;

import opendoja.host.OpenDoJaLog;

import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.EOFException;
import java.io.IOException;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicReference;
import java.util.concurrent.ConcurrentLinkedQueue;

public final class DirectCoopSession implements AutoCloseable {
    private static final int MAX_MESSAGE = 16 << 20;
    private final Socket socket = new Socket();
    private final DataInputStream input;
    private final DataOutputStream output;
    private final int localPlayer;
    private final AtomicReference<PlayerState> remoteState = new AtomicReference<>();
    private final AtomicReference<WorldState> remoteWorld = new AtomicReference<>();
    private final AtomicBoolean revived = new AtomicBoolean();
    private final AtomicInteger pendingDamage = new AtomicInteger();
    private final ConcurrentLinkedQueue<ClientEffects> pendingEffects =
            new ConcurrentLinkedQueue<>();
    private volatile boolean closed;
    private volatile double pingMillis = Double.NaN;
    private long sequence;
    private long lastPing;
    private long lastEffectsSequence;

    public DirectCoopSession(String host, int port, int localPlayer) throws IOException {
        this.localPlayer = localPlayer;
        socket.connect(new InetSocketAddress(host, port), 10_000);
        socket.setTcpNoDelay(true);
        input = new DataInputStream(socket.getInputStream());
        output = new DataOutputStream(socket.getOutputStream());
        send(CoopProtocol.hello(localPlayer));
        Thread.ofVirtual().name("lpsh-coop-reader-p" + localPlayer).start(this::readLoop);
    }

    public void update(PlayerState local) throws IOException {
        send(CoopProtocol.playerState(++sequence, local));
        long now = System.nanoTime();
        if (now - lastPing >= 500_000_000L) {
            lastPing = now;
            send(CoopProtocol.heartbeat(CoopProtocol.PING, now));
        }
    }

    public PlayerState remoteState() {
        PlayerState value = remoteState.get();
        return value == null ? null : value.copy();
    }

    public WorldState remoteWorld() {
        return remoteWorld.get();
    }

    public void sendWorld(WorldState state) throws IOException {
        send(CoopProtocol.worldState(state));
    }

    public void sendCheckpoint(WorldState state) throws IOException {
        send(CoopProtocol.checkpoint(state));
    }

    public double pingMillis() {
        return pingMillis;
    }

    public boolean consumeRevive() {
        return revived.getAndSet(false);
    }

    public void sendRevive() throws IOException {
        send(new byte[]{CoopProtocol.REVIVE, (byte) (localPlayer == 1 ? 2 : 1)});
    }

    public void sendDamage(int amount) throws IOException {
        if (amount > 0) {
            send(CoopProtocol.damage(localPlayer == 1 ? 2 : 1, amount));
        }
    }

    public void sendEffects(ClientEffects effects) throws IOException {
        if (effects != null && !effects.isEmpty()) {
            send(CoopProtocol.clientEffects(effects));
        }
    }

    public ClientEffects pollEffects() {
        return pendingEffects.poll();
    }

    public int consumeDamage() {
        return pendingDamage.getAndSet(0);
    }

    private void readLoop() {
        try {
            while (!closed) {
                int length = input.readInt();
                if (length <= 0 || length > MAX_MESSAGE) {
                    throw new IOException("invalid co-op message length");
                }
                byte[] message = input.readNBytes(length);
                if (message.length != length) {
                    throw new EOFException();
                }
                switch (CoopProtocol.type(message)) {
                    case CoopProtocol.HELLO -> {
                        CoopProtocol.HelloMessage hello = CoopProtocol.readHello(message);
                        if (hello.version() != CoopProtocol.VERSION
                                || hello.player() == localPlayer) {
                            throw new IOException("incompatible co-op peer protocol="
                                    + hello.version() + " player=" + hello.player());
                        }
                    }
                    case CoopProtocol.PLAYER_STATE ->
                            remoteState.set(CoopProtocol.readPlayerState(message).state());
                    case CoopProtocol.SNAPSHOT_CHUNK ->
                            remoteWorld.set(CoopProtocol.readWorldState(message));
                    case CoopProtocol.CHECKPOINT_CHUNK ->
                            remoteWorld.set(CoopProtocol.readWorldState(message));
                    case CoopProtocol.PING -> send(CoopProtocol.heartbeat(CoopProtocol.PONG,
                            CoopProtocol.readHeartbeat(message, CoopProtocol.PING)));
                    case CoopProtocol.PONG -> {
                        long sent = CoopProtocol.readHeartbeat(message, CoopProtocol.PONG);
                        double current = Math.max(0, System.nanoTime() - sent) / 1_000_000d;
                        pingMillis = Double.isFinite(pingMillis)
                                ? pingMillis * 0.7 + current * 0.3 : current;
                    }
                    case CoopProtocol.REVIVE -> {
                        if (message.length >= 2 && (message[1] & 0xff) == localPlayer) {
                            revived.set(true);
                        }
                    }
                    case CoopProtocol.DAMAGE -> {
                        CoopProtocol.DamageMessage damage = CoopProtocol.readDamage(message);
                        if (damage.targetPlayer() == localPlayer && damage.amount() > 0) {
                            pendingDamage.accumulateAndGet(damage.amount(),
                                    (current, added) -> (int) Math.min(Integer.MAX_VALUE,
                                            (long) current + added));
                        }
                    }
                    case CoopProtocol.EVENT -> {
                        ClientEffects effects = CoopProtocol.readClientEffects(message);
                        if (effects.sequence() > lastEffectsSequence) {
                            lastEffectsSequence = effects.sequence();
                            pendingEffects.add(effects);
                        }
                    }
                    case CoopProtocol.DISCONNECT -> close();
                    default -> {
                        // World/checkpoint messages are handled by the authoritative bridge.
                    }
                }
            }
        } catch (IOException exception) {
            if (!closed) {
                OpenDoJaLog.warn(DirectCoopSession.class,
                        "Co-op connection stopped: " + exception.getMessage());
            }
            close();
        }
    }

    private void send(byte[] message) throws IOException {
        synchronized (output) {
            if (closed) throw new IOException("co-op session is closed");
            output.writeInt(message.length);
            output.write(message);
            output.flush();
        }
    }

    @Override
    public void close() {
        if (closed) return;
        closed = true;
        try {
            socket.close();
        } catch (IOException ignored) {
        }
    }
}

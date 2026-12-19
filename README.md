#  kvcluster

A small C++20 distributed in-memory KV store with a bRPC service layer and consistent-hash routing.

## overview
`kvcluster` is KV project and each servier node run an independent in-memory key-value store and exposes `Set`, `Get` and `Del` RPC methods through bRPC. A client-side `router` maps a key to a server node using a consistent-hash ring.

## Architecture
```text
+---------------------+          +------------------------+
|   kv_client         |  ----->  |         router         |
|(client API / RPC)   |          |   key -> node config   |
+---------------------+          +------------------------+
                                        |
                                        |
                                        v
+---------------------+          +------------------------+
|   cluster_config    |  <-----  |    consistent-hash     |
|  node name -> addr  | nodename |   virtual-node ring    |
+---------------------+          +------------------------+
          |
          | IP:port
          v
+---------------------+
|   bRPC / protobuf   |
|                     |
+---------------------+
      |
      v   
+----------+    +----------+    +----------+    +----------+
|  node-1  |    |  node-2  |    |  node-3  |    |  node-4  |
|kv_service|    |kv_service|    |kv_service|    |kv_service|
| kv_store |    | kv_store |    | kv_store |    | kv_store |
+----------+    +----------+    +----------+    +----------+
```
The server nodes do not build a hash ring and do not route requests. Each node handles only the requests send to it and stores data in its own local `kv_store`.

The consistent-hash ring stores server node names and virtual-node positions. It does not store IP addresses or ports.The address is resolved separately through `cluster_config`.

## Components
| Component | Responsibility |
| --- | --- |
| `cluster_config` | Loads the cluster configuration from `conf/cluster.conf`; stores node names, addresses, and virtual-node counts; provides node lookup by name |
| `consistent_hash` | Builds the hash ring and maps a key to a server node name |
| `router` | Client-side routing: maps a key to the target node's configuration and address |
| `kv_client` | Sends bRPC `Set`, `Get`, and `Del` requests to the server selected by `router` |
| `kv_service` | Server-side bRPC service implementation for KV operations |
| `kv_store` | Per-node in-memory key-value store that maps each key to `Value{data, version}` |
| `shard_lock` | Sharded lock layer that splits the key space into multiple lock shards, allowing concurrent access to different shards while serializing access to the same shard |
| `server_main` | Entry point that starts one KV server node process |
| `ring_dump` | Diagnostic tool that dumps the hash ring contents and reports distribution/skew |

## Request Flow

### Set

1. The client constructs a `SetRequest` containing `key` and `data`.
2. The client calls `router.route(key)`.
3. Inside `router`, `consistent_hash.route(key)` returns the target `server_name`.
4. `router` calls `cluster_config.find_node_by_name(server_name)` and returns the target `node_config`, which includes the server address.
5. `kv_client` sends the `SetRequest` to that address over bRPC.
6. The target node's `kv_service` calls `kv_store.set(key, data)`.
7. `kv_store` stores `key -> Value{data, version}` in its local `unordered_map`. The map uses its hash function to choose a bucket and compares keys to handle collisions.
8. `kv_service` sets `SetResponse.success` and returns the response to the client.

### Get

1. The client constructs a `GetRequest` containing `key`.
2. The client calls `router.route(key)` and selects the target server node using the same routing process as `Set`.
3. `kv_client` sends the `GetRequest` to the target address over bRPC.
4. The target node's `kv_service` calls `kv_store.get(key)`.
5. `kv_store` hashes the key to find the local bucket, compares the stored key, and returns an optional `Value`.
6. `kv_service` sets `GetResponse.found`, `GetResponse.data`, and `GetResponse.version`.
7. The response is returned to the client.

### Del

1. The client constructs a `DelRequest` containing `key`.
2. The client calls `router.route(key)` and selects the target server node using the same routing process as `Set`.
3. `kv_client` sends the `DelRequest` to the target address over bRPC.
4. The target node's `kv_service` calls `kv_store.del(key)`.
5. `kv_service` sets `DelResponse.deleted` and returns the response to the client.

### notice
Routing depends only on the key, not on `data`. The target server node does not build a hash ring or route the request again.

## Configuration

The cluster configuration is stored in `conf/cluster.conf` and can be edited as needed.
Changes take effect after restarting the server or client.
```conf
# [vnodes] must come before [nodes]
[vnodes] # Virtual-node counts
default = 64

[nodes]
node-1      127.0.0.1:8000
node-2      127.0.0.1:8001
node-7      127.0.0.1:9999     256
node-3      127.0.0.1:8002
node-5      127.0.0.1:8004
server_name 127.0.0.1:8009
```
Each entry in `[nodes]` maps a `server_name` to its `IP:port` address.
### notice
`[vnodes]` should declared before `[nodes]`

## Build & Run

### Requirements:

- C++20 compiler
- CMake (tested with CMake 4.5)
- Protobuf
- bRPC

### Build:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$HOME/brpc-install"
cmake --build build -j
```

### Start a node:

```bash
./build/kv_server --conf conf/cluster.conf --id node-1
```

Start the other nodes in separate terminals or processes with `--id node-2` and so on.

### Run the client test:

```bash
./build/test_client
```

### Run ring distribution diagnostics:

```bash
./build/kv_ring_dump --vnodes=64 --keys=100000 node-1 node-2
```
The positional arguments after the options are the node names included in the ring.
### notice
The node names passed to kv_ring_dump should match the node names in the configuration if you want the ring to represent the actual cluster.

## Tests

- `test_config` — tests configuration parsing and validation.
- `test_shard_lock` — tests sharded lock behavior.
- `test_kv_store` — tests local KV store operations.
- `test_ring_dump` — tests consistent-hash ring behavior and distribution.
- `test_service` — tests server-side KV service behavior.
- `test_client` — tests the end-to-end bRPC `Set`/`Get`/`Del` flow.
- `test_router` — tests key-to-node routing.


## Design Notes

- The router calls `consistent_hash.route(key)` to get the `server_name`, then calls `cluster_config.find_node(server_name)` to get the target `node_config`, including its address.
- The main goal of consistent hashing is to minimize the number of keys remapped when nodes are added or removed.
- Virtual nodes help distribute keys more evenly across server nodes.
- `consistent_hash` uses a stable hash function (FNV-1a with mixing) to generate deterministic ring positions and improve key distribution. `kv_store` uses `std::hash` only to select a local bucket in its `unordered_map`; this hash does not affect cluster routing.
- Server nodes only store data in their local `kv_store`. All routing is performed by the client before sending the request.
- To reduce contention, `shard_lock` uses sharded locks, with each key assigned to a lock shard by its hash.

## License

MIT License. See [LICENSE](LICENSE).
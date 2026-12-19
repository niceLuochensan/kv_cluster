#  kvcluster

It is a small KV store, with a bRPC service layer and a consistent-hash ring.

## overview
`kvcluster` is a KV project,each servier node run in independence, and using `Set`, `Get`, and `Del` RPC methods through bRPC.
Then client using `router` maps a key, to get the server node.

## Architecture
```text
+---------------------+          +------------------------+
|   kv_client         |  ----->  |         router         |
| (client API / RPC)  |          |   key -> node config   |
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
All in all, server nodes don't build the hash ring and don't route requests.
- consistent-hash:\
Storing server names and virtual-node positions
- cluster-config:\
Storing `server_name IP:Port`

## Components

- **cluster_config**: Loads `conf/cluster.conf`. Stores node name, address, and vnode count (`vnodes` is optional).
- **consistent_hash**: Builds the hash ring. Stores mapping between node and virtual nodes.
- **router**: Maps a key to target server node. Calls `consistent_hash.route(key)` to get server name, then gets node config via `cluster_config.find_node(...)`.
- **kv_client**: Client RPC wrapper. Uses router to pick node and sends `Set`, `Get`, `Del` requests over bRPC.
- **kv_service**: Server side bRPC service. Handles `Set`, `Get`, `Del` and calls local `kv_store`.
- **kv_store**: Local in-memory KV store for one node. Stores key -> `Value` (contains `data` and `version`).
- **shard_lock**: Lock shards for `kv_store`. Different shards can be accessed in parallel; same shard is locked.
- **server_main**: Starts one server process. Loads config, creates store, registers service, starts bRPC.
- **ring_dump**: Tool to dump hash ring and check distribution/skew.

## Request Flow

### Set
1. Client calls `router.route(key)`.
2. `router` uses `consistent_hash` to get `server_name`, then looks up the IP:port via `cluster_config`.
3. `kv_client` sends `SetRequest` to that node over bRPC.
4. Target node's `kv_service` calls `kv_store.set(key, data)` and returns `SetResponse`.

### Get / Del
Follow the same routing as `Set`. 
- `Get`: server calls `kv_store.get(key)` and returns `found`, `data`, `version`.
- `Del`: server calls `kv_store.del(key)` and returns `deleted`.

## Configuration

The cluster configuration is stored in `conf/cluster.conf` and can be edited if needed.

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
`[nodes]` maps a `server_name` to its `IP:port` address. `[vnodes]` should declared before `[nodes]`.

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

Start the other nodes in separate terminals or processes with `--id node-2`, etc.

### Run the client test:

```bash
./build/test_client
```

### Run ring distribution diagnostics:

```bash
./build/kv_ring_dump --vnodes=64 --keys=100000 node-1 node-2
```
The positional arguments after the options are the node names included in the ring.\
Note: The node names passed to kv_ring_dump should match the node names in the configuration.

## Tests

- `test_config` — config parse and validation.
- `test_shard_lock` — sharded lock behavior.
- `test_kv_store` — local KV store operations.
- `test_ring_dump` — consistent-hash ring and distribution.
- `test_service` — server KV service.
- `test_client` — end-to-end bRPC `Set`/`Get`/`Del`.
- `test_router` — key-to-node routing.


## Design Notes

- How it works:\
The router calls `consistent_hash.route(key)` to get the `server_name`, then calls `cluster_config.find_node(server_name)` to get the target `node_config`, including its address.
- Why use consistent hash:\
If we use hash without consistent, nodes are unevenly distributed. The main goal is to minimize the number of keys remapped when nodes are added or removed.
- Why use Virtual Nodes:\ 
Virtual nodes help distribute keys more evenly across server nodes.
- But why the consistent hash not use in store:\
`kv_store` uses `std::hash` only to select a local bucket in its `unordered_map`; this hash does not affect cluster routing.

## License

MIT License. See [LICENSE](LICENSE).
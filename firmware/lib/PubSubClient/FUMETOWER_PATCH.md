# Local change to PubSubClient 2.8

This is PubSubClient 2.8.0 by Nicholas O'Leary (MIT, see LICENSE.txt), copied here so that one check could be added.

In `src/PubSubClient.cpp`, `PubSubClient::loop()` now ignores a PUBLISH packet whose topic (and, for QoS 1, message id) would reach past the bytes held in the buffer. The firmware sets a Stream to receive large payloads; with a Stream set the library keeps packets that are larger than its buffer, and the unchecked topic length would then let a hostile broker make `memmove` run past the buffer. The change is marked "FumeTower patch" in the source.

Tests and examples were left out of this copy.

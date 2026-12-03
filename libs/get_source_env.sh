# Revisions are deliberately pinned until the sing-box API migration is tested.
# sing-box is upstream SagerNet/sing-box v1.14.7 (commit 36c518d82febfc36a2ce65ab5557ab14948e9afa).
# The MatsuriDayo forks (sing-quic, libneko) are gone: sing-quic is a normal
# upstream Go module now, and libneko was replaced by own code (see core.go).
export COMMIT_SING_BOX="36c518d82febfc36a2ce65ab5557ab14948e9afa"

# Override this URL when testing a compatible maintained fork.
export SING_BOX_REPO="${SING_BOX_REPO:-https://github.com/SagerNet/sing-box.git}"

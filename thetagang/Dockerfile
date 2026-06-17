# Slim, gateway-free ThetaGang image.
#
# Installs the UNMODIFIED upstream ThetaGang from PyPI. It does NOT bundle TWS
# or IB Gateway — the bot connects to the separate gnzsnz ib-gateway container
# via --without-ibc (see docker-compose.yml). Bumping ThetaGang is a one-line
# version change here; no fork to maintain.
#
# Two-stage build so the runtime image stays slim *and* the build can't fail on
# a missing compiler: the builder (the full python image, which ships a C/C++
# toolchain) turns ThetaGang and its whole dependency tree into wheels; the slim
# runtime then installs those prebuilt wheels with no compiler and no index.
# This matters if a dependency lacks a prebuilt wheel for the target platform
# (more common on aarch64) and would otherwise need to be compiled from source.

# Pin to a known-good upstream release. Bump as new versions are validated.
ARG THETAGANG_VERSION=2.0.2

# ---- builder: has a C/C++ toolchain; produces wheels ----
FROM python:3.12 AS builder
ARG THETAGANG_VERSION
RUN pip wheel --no-cache-dir --wheel-dir /wheels "thetagang==${THETAGANG_VERSION}"

# ---- runtime: slim, installs the prebuilt wheels only ----
FROM python:3.12-slim
ARG THETAGANG_VERSION

# Install from the local wheels only — no compiler and no network index needed.
COPY --from=builder /wheels /wheels
RUN pip install --no-cache-dir --no-index --find-links=/wheels \
        "thetagang==${THETAGANG_VERSION}" \
    && rm -rf /wheels

# Telegram run-result wrapper (pure stdlib, no extra deps). The scheduler calls
# `python /opt/notify.py thetagang ...`; see docker-compose.yml.
COPY notify.py /opt/notify.py

# IV-rank gate (pure stdlib). Wraps the run: on low-IV days it swaps in a temp
# config that opens no new puts (manage-only). See docs/OPERATING_SPEC.md.
COPY iv_gate.py /opt/iv_gate.py

WORKDIR /etc/thetagang

# `thetagang` is the console script. The scheduler invokes the full command;
# this default is used for `docker compose run`/`docker run` convenience.
ENTRYPOINT ["thetagang"]
CMD ["--without-ibc", "--config", "/etc/thetagang/thetagang.toml"]

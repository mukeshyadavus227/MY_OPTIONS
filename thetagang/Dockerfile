# Slim, gateway-free ThetaGang image.
#
# This installs the UNMODIFIED upstream ThetaGang from PyPI. It does NOT bundle
# TWS or IB Gateway — the bot connects to the separate gnzsnz ib-gateway
# container via --without-ibc (see docker-compose.yml). Bumping ThetaGang is a
# one-line version change here; no fork to maintain.

FROM python:3.12-slim

# Pin to a known-good upstream release. Bump as new versions are validated.
ARG THETAGANG_VERSION=2.0.2

RUN pip install --no-cache-dir "thetagang==${THETAGANG_VERSION}"

# Telegram run-result wrapper (pure stdlib, no extra deps). The scheduler calls
# `python /opt/notify.py thetagang ...`; see docker-compose.yml.
COPY notify.py /opt/notify.py

WORKDIR /etc/thetagang

# `thetagang` is the console script. The scheduler invokes the full command;
# this default is used for `docker compose run`/`docker run` convenience.
ENTRYPOINT ["thetagang"]
CMD ["--without-ibc", "--config", "/etc/thetagang/thetagang.toml"]

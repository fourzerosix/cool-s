# syntax=docker/dockerfile:1
# cool-s image: one static binary on Alpine, non-root, amd64 and arm64.
#
#   docker build -t cool-s .
#   docker run --rm -it cool-s                      # draw it
#   docker run --rm -it cool-s -o -t ice            # flags go straight on the end
#   docker run --rm cool-s -f --plain               # no TTY needed

FROM alpine:3.22 AS build
RUN apk add --no-cache gcc musl-dev make
WORKDIR /src
COPY . .
RUN make LDFLAGS="-static -s" && ./cool-s --version

FROM alpine:3.22
LABEL org.opencontainers.image.title="cool-s" \
      org.opencontainers.image.description="Draw the legendary Cool S in your terminal" \
      org.opencontainers.image.source="https://github.com/fourzerosix/cool-s" \
      org.opencontainers.image.url="https://fourzerosix.github.io/cool-s/" \
      org.opencontainers.image.licenses="GPL-3.0-or-later"
COPY --from=build /src/cool-s /usr/local/bin/cool-s
COPY --from=build /src/LICENSE /usr/share/licenses/cool-s/LICENSE
USER nobody
# Docker does not pass your terminal's color support through, and nearly every terminal has it.
ENV LANG=C.UTF-8 TERM=xterm-256color COLORTERM=truecolor
ENTRYPOINT ["cool-s"]

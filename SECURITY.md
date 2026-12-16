# Security policy

DoorMutex runs in your home network: a hub with a web UI and an API, a companion on your computer, and a light on your Wi-Fi. What it protects is listed in the README under [Security & privacy](README.md#security--privacy).

## Reporting a vulnerability

Please report it **privately**, not in a public issue:

1. Open the repository's [Security tab](https://github.com/padalton/doormutex/security) and choose **Report a vulnerability** ([direct link](https://github.com/padalton/doormutex/security/advisories/new)). You need a GitHub account; the report is visible only to you and the maintainer.
2. Say what is affected (hub, companion, widget, Stream Deck plugin, firmware, a release file or the container image), which version, and how to reproduce it. A proof of concept helps, but is not required.

You get an answer within 14 days – usually sooner, but this is a project run in spare time. If the report holds, the fix goes into a new release, the release notes name the vulnerability, and you are credited there unless you would rather not be.

Please give it that time before you publish details.

## What counts

- Getting at the hub's API, its tokens or the stored Google tokens without a valid token or login
- A token limited to one profile reaching another profile
- Running code on the hub, the companion's computer or the light through their inputs (API, MQTT, calendar data, firmware updates over the air)
- Release files or images that do not match what the signed `checksums.txt` says ([how to verify a release](RELEASING.md#verify-a-release))

Not a vulnerability of this project: what someone can do who already has an admin token, the hub's secret key or shell access to its host; the security of your MQTT broker, your Wi-Fi or Home Assistant; and MQTT without TLS if you chose to run it that way.

## Supported versions

Fixes go into the newest [release](https://github.com/padalton/doormutex/releases). Older releases are not patched – the fix is the update.

## Other repositories

The Android app and the website have their own repositories, [doormutex-android](https://github.com/padalton/doormutex-android) and [doormutex-site](https://github.com/padalton/doormutex-site). A vulnerability in either can be reported here, in the same way.

## Electrical safety

The light charges and runs a lithium-ion cell. A fault in the circuit, the board or the enclosure that could overheat a cell or start a fire is not a secret to keep: please open a normal [issue](https://github.com/padalton/doormutex/issues) at once, so that everyone who builds one sees it. See [Battery & safety](README.md#battery--safety).

#!/bin/sh
# Sends a pretend text to the desk server, like the iPhone Shortcut will.
# Usage: sh server/send-test.sh "your message"   (run from the noraswioterminal folder)
cd "$(dirname "$0")/.." || exit 1
CODE=$(sed -n 's/.*DESK_CODE *"\(.*\)"/\1/p' deskdisplay/DeskDisplay/secrets.h)
HOST=$(sed -n 's/.*SERVER_HOST *"\(.*\)"/\1/p' deskdisplay/DeskDisplay/secrets.h)
MESSAGE=${1:-hello from the Mac}
curl -s -X POST "https://$HOST/text" \
  -H "X-Code: $CODE" -H "content-type: application/json" \
  --data "$(python3 -c 'import json,sys; print(json.dumps({"from": "aborshawn", "message": sys.argv[1]}))' "$MESSAGE")"

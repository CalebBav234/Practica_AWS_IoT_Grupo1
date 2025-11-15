import json
import boto3

# Load configuration from local JSON file
with open("config.json") as f:
    CONFIG = json.load(f)


# Create AWS IoT Data client
iot = boto3.client('iot-data', region_name='us-east-2')  

def lambda_handler(event, context):
    response_text = "Sorry, I didn't catch that."

    # Get the unique user ID from the Alexa session
    user_id = event['session']['user']['userId']

      # Lookup the user's configured IoT devices ("things") from the CONFIG
    user_things = CONFIG.get("users", {}).get(user_id, {}).get("things", {})

     # If no devices are configured for this user, return early
    if not user_things:
        return build_response("No smart things configured for your account.")
    
     # Use the first configured device for this session
    thing_name = list(user_things.keys())[0]
    thing_friendly_name = user_things[thing_name]

    # Helper function to convert RGB values to basic colors (red, green, blue)
    def rgb_to_basic_color(r, g, b):
        if r >= g and r >= b:
            return "red"
        elif g >= r and g >= b:
            return "green"
        else:
            return "blue"
        
    # Get any existing session attributes
    session_attributes = event.get("session", {}).get("attributes", {})

    try:

         # Determine the type of Alexa request (LaunchRequest, IntentRequest, etc.)
        request_type = event["request"]["type"]
        if request_type == "LaunchRequest":

            # Welcome message when the skill is launched
            response_text = (
                f"Welcome to Color Controller. You can control {thing_friendly_name}. "
                "Say set color to red, green, or blue, ask what color it is now, "
                "or ask what the previous color was."
            )
        elif request_type == "IntentRequest":

             # Handle different user intents
            intent_name = event["request"]["intent"]["name"]
            if intent_name == "SetColorIntent":

                # Extract the desired color from Alexa's slot value
                color = event["request"]["intent"]["slots"]["Color"]["value"].upper()
                valid_colors = ["RED", "GREEN", "BLUE"]

                # Check if the color is valid
                if color not in valid_colors:
                    response_text = f"Invalid color: {color.lower()}."
                else:

                    # Get the current shadow state of the IoT device
                    shadow = iot.get_thing_shadow(thingName=thing_name)
                    shadow_payload = json.loads(shadow['payload'].read())
                    reported = shadow_payload.get("state", {}).get("reported", {})
                    desired = shadow_payload.get("state", {}).get("desired", {})

                     # Determine the current color
                    current_color = None
                    if "color" in desired:
                        current_color = desired["color"].lower()
                    elif "r" in reported and "g" in reported and "b" in reported:
                        r, g, b = reported.get("r", 0), reported.get("g", 0), reported.get("b", 0)
                        current_color = rgb_to_basic_color(r, g, b)
                    if not current_color:
                        current_color = reported.get("dominant_color", None)
                        if current_color:
                            current_color = current_color.lower()

                    # Store current color in session attributes for later retrieval
                    session_attributes['previous_color'] = current_color

                    # Update the device shadow with the desired color
                    shadow_payload = {"state": {"desired": {"color": color}}}
                    iot.update_thing_shadow(thingName=thing_name, payload=json.dumps(shadow_payload))

                    # Respond to the user
                    response_text = f"Setting color of {thing_friendly_name} to {color.lower()}."
            elif intent_name == "GetColorIntent":

                 # Get current color from device shadow
                shadow = iot.get_thing_shadow(thingName=thing_name)
                shadow_payload = json.loads(shadow['payload'].read())
                reported = shadow_payload.get("state", {}).get("reported", {})
                desired = shadow_payload.get("state", {}).get("desired", {})

                # Determine basic color (desired -> reported -> dominant_color)
                basic_color = None
                if "color" in desired:
                    basic_color = desired["color"].lower()
                elif "r" in reported and "g" in reported and "b" in reported:
                    r, g, b = reported.get("r",0), reported.get("g",0), reported.get("b",0)
                    basic_color = rgb_to_basic_color(r, g, b)
                if not basic_color:
                    basic_color = reported.get("dominant_color", None)
                    if basic_color:
                        basic_color = basic_color.lower()

                # Respond with current color
                response_text = f"The current color of {thing_friendly_name} is {basic_color}." if basic_color else "I'm not sure what the current color is."

            elif intent_name == "GetPreviousColorIntent":
                
                # Retrieve previously stored color from session
                previous_color = session_attributes.get("previous_color")
                if previous_color:
                    response_text = f"The previous color of {thing_friendly_name} was {previous_color}."
                else:
                    response_text = "I don’t have a previous color recorded in this session."

            elif intent_name == "AMAZON.HelpIntent":
                # Provide help instructions to the user
                response_text = (
                    f"You can control {thing_friendly_name} by saying set color to red, green, or blue, "
                    "ask what color it is now, or ask what the previous color was."
                )

            elif intent_name in ["AMAZON.StopIntent", "AMAZON.CancelIntent"]:
                # Stop or cancel intent
                response_text = "Goodbye!"

    except Exception as e:
        # Catch all errors and respond gracefully
        print("Error:", e)
        response_text = "Sorry, there was an error communicating with your device."

    # Build and return the final Alexa response
    return build_response(response_text, session_attributes)


def build_response(text, session_attributes=None):
    return {
        "version": "1.0",
        "sessionAttributes": session_attributes if session_attributes else {},
        "response": {
            "outputSpeech": {"type": "PlainText", "text": text},
            "shouldEndSession": False
        }
    }
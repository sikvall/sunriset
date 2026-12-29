# Bash completion for sunriset
_sunriset()
{
	local cur prev opts
	COMPREPLY=()
	cur="${COMP_WORDS[COMP_CWORD]}"
	prev="${COMP_WORDS[COMP_CWORD-1]}"

	opts="--lat --long --lon -g --grid --dx --greyline-window
	      -d --date --date-start --date-end -m --month -y --year
	      -u --utc -t --tz --eu-dst --us-dst --dst-start --dst-end --dst-offset
	      -H --height --screening-height --layer -c --civil -n --nautical
	      -a --astronomical --twilight --angle --no-refraction
	      -M --moon --moon-icons --now --at --photo --map --watch
	      -f --format -j --json -C --columns -s --seconds
	      --no-header --color --no-color --config --config-create --query
	      -h --help -v --version"

	case "${prev}" in
	-f|--format)
		COMPREPLY=( $(compgen -W "table csv json" -- "${cur}") )
		return 0
		;;
	--twilight)
		COMPREPLY=( $(compgen -W "official civil nautical astronomical" -- "${cur}") )
		return 0
		;;
	--layer)
		COMPREPLY=( $(compgen -W "d e f2" -- "${cur}") )
		return 0
		;;
	-t|--tz)
		COMPREPLY=( $(compgen -W "local +00:00 +01:00 +02:00 -05:00 -08:00" -- "${cur}") )
		return 0
		;;
	-m|--month)
		COMPREPLY=( $(compgen -W "jan feb mar apr may jun jul aug sep oct nov dec" -- "${cur}") )
		return 0
		;;
	--config)
		COMPREPLY=( $(compgen -f -- "${cur}") )
		return 0
		;;
	-C|--columns)
		COMPREPLY=( $(compgen -W "date sunrise sunset noon daylight night sunrise_az sunset_az noon_el delta bar moonrise moonset moon status" -- "${cur}") )
		return 0
		;;
	esac

	if [[ "${cur}" == -* ]]; then
		COMPREPLY=( $(compgen -W "${opts}" -- "${cur}") )
	fi
}
complete -F _sunriset sunriset
